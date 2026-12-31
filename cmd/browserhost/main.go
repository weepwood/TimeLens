// M0 is a one-shot loopback probe. It has no recorder, history or URL access.
package main

import (
	"encoding/binary"
	"encoding/json"
	"errors"
	"io"
	"os"
	"timelens/internal/policy"
)

func serve(r io.Reader, w io.Writer) error {
	var n uint32
	if e := binary.Read(r, binary.LittleEndian, &n); e != nil {
		return e
	}
	if n == 0 || n > 4096 {
		return errors.New("length")
	}
	buf := make([]byte, n)
	if _, e := io.ReadFull(r, buf); e != nil {
		return e
	}
	var pair struct{ Before, After policy.Snapshot }
	if err := json.Unmarshal(buf, &pair); err != nil {
		return err
	}
	res, err := json.Marshal(map[string]bool{"match": policy.Match(pair.Before, pair.After)})
	if err != nil {
		return err
	}
	if err = binary.Write(w, binary.LittleEndian, uint32(len(res))); err != nil {
		return err
	}
	_, err = w.Write(res)
	return err
}
func main() {
	if serve(os.Stdin, os.Stdout) != nil {
		os.Exit(1)
	}
}
