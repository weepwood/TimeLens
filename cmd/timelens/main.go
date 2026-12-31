// TimeLens M0 is a diagnostic tool. It never starts a background recorder.
package main

import (
	"context"
	"crypto/rand"
	"encoding/hex"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"github.com/zalando/go-keyring"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"time"
	"timelens/internal/store"
)

func main() {
	native := flag.Bool("native", false, "test capture and OCR of the bundled sample window")
	vault := flag.Bool("keyring", false, "test a disposable system credential")
	report := flag.String("package-report", "", "verify a synthetic packaged probe report")
	flag.Parse()
	if err := run(*native, *vault, *report); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
func run(native, vault bool, report string) (err error) {
	var sample store.Sample
	if report != "" {
		b, e := os.ReadFile(report)
		if native || e != nil || json.Unmarshal(b, &sample) != nil || !sample.Packaged {
			return errors.New("invalid packaged probe")
		}
	}
	if native {
		exe, e := os.Executable()
		if e != nil {
			return e
		}
		name := "TimeLensProbe.exe"
		if runtime.GOOS == "darwin" {
			name = "TimeLensProbe.app/Contents/MacOS/TimeLensProbe"
		}
		ctx, cancel := context.WithTimeout(context.Background(), 45*time.Second)
		defer cancel()
		out, e := exec.CommandContext(ctx, filepath.Join(filepath.Dir(exe), name)).CombinedOutput()
		if e != nil {
			return fmt.Errorf("native probe failed: %w", e)
		}
		if runtime.GOOS == "windows" {
			if json.Unmarshal(out, &sample) != nil || sample.Packaged {
				return errors.New("invalid windows report")
			}
		} else if strings.TrimSpace(strings.ReplaceAll(string(out), "\r", "")) != "capture=ok\nen-US=ok\nzh-Hans-CN=ok" {
			return errors.New("unexpected probe report")
		}
	}
	key := make([]byte, 32)
	if _, err = rand.Read(key); err != nil {
		return err
	}
	if vault {
		const service = "TimeLens-M0"
		id := rand.Text()
		if err = keyring.Set(service, id, hex.EncodeToString(key)); err != nil {
			return errors.New("credential write failed")
		}
		defer func() {
			if keyring.Delete(service, id) != nil {
				err = errors.Join(err, errors.New("credential cleanup failed"))
				return
			}
			if _, e := keyring.Get(service, id); !errors.Is(e, keyring.ErrNotFound) {
				err = errors.Join(err, errors.New("credential deletion unverified"))
				return
			}
			fmt.Println("keyring=ok")
		}()
		s, e := keyring.Get(service, id)
		if e != nil || s != hex.EncodeToString(key) {
			return errors.New("credential read failed")
		}
	}
	if report != "" || (native && runtime.GOOS == "windows") {
		if err = store.RoundTrip(key, sample); err != nil {
			return err
		}
		fmt.Printf("capture=ok packaged=%v png=%d bytes OCR -> encrypted FTS -> reopened image=identical delete=ok\n", sample.Packaged, len(sample.Image))
	}
	if err = store.Check(key); err != nil {
		return fmt.Errorf("database: %w", err)
	}
	fmt.Println("sqlcipher=ok wrong-key=rejected fts5=ok delete=ok")
	return nil
}
