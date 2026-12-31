//go:build !cgo

package store

import "errors"

func Check([]byte) error                   { return errors.New("SQLCipher unavailable: enable CGO and sqlite_fts5") }
func RoundTrip(key []byte, s Sample) error { return Check(key) }
