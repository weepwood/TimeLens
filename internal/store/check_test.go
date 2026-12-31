//go:build cgo

package store

import "testing"

func TestCipherFTS(t *testing.T) {
	if err := Check(make([]byte, 32)); err != nil {
		t.Fatal(err)
	}
	if _, err := open("", nil); err == nil {
		t.Fatal("accepted missing key")
	}
}
