//go:build cgo

package store

import (
	"bytes"
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"testing"
)

func TestUncleanExit(t *testing.T) {
	const marker = "TL_WAL_SYNTHETIC_97254"
	key := bytes.Repeat([]byte{9}, 32)
	if path := os.Getenv("TL_TEST_CHILD_PATH"); path != "" {
		db, e := open(path, key)
		if e != nil {
			t.Fatal(e)
		}
		if _, e = db.Exec("PRAGMA journal_mode=WAL;CREATE TABLE test(x);INSERT INTO test VALUES(?);", marker); e != nil {
			t.Fatal(e)
		}
		if _, e = db.Exec("BEGIN;DELETE FROM test;"); e != nil {
			t.Fatal(e)
		}
		os.Exit(42)
	}
	path := filepath.Join(t.TempDir(), "recover.db")
	cmd := exec.Command(os.Args[0], "-test.run=^TestUncleanExit$")
	cmd.Env = append(os.Environ(), "TL_TEST_CHILD_PATH="+path)
	out, e := cmd.CombinedOutput()
	var exit *exec.ExitError
	if !errors.As(e, &exit) || exit.ExitCode() != 42 {
		t.Fatalf("child %v %s", e, out)
	}
	for _, name := range []string{path, path + "-wal", path + "-shm"} {
		b, e := os.ReadFile(name)
		if e != nil || bytes.Contains(b, []byte(marker)) {
			t.Fatalf("sidecar %s %v", filepath.Base(name), e)
		}
	}
	db, e := open(path, key)
	if e != nil {
		t.Fatal(e)
	}
	defer db.Close()
	var text string
	if e = db.QueryRow("SELECT x FROM test").Scan(&text); e != nil || text != marker {
		t.Fatal("recovery failed", e)
	}
}
func TestTokens(t *testing.T) {
	if got := terms("时 光 机\nGo"); got != "时光 光机 Go" {
		t.Fatal(got)
	}
	if RoundTrip(make([]byte, 32), Sample{Text: "TIMELENS 时光机"}) == nil {
		t.Fatal("accepted missing image")
	}
}
