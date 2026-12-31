//go:build cgo

package store

import (
	"bytes"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestSession(t *testing.T) {
	path := filepath.Join(t.TempDir(), "history.db")
	key := bytes.Repeat([]byte{6}, 32)
	h, e := NewHistory(path, key)
	if e != nil {
		t.Fatal(e)
	}
	check := func(e error) {
		t.Helper()
		if e != nil {
			t.Fatal(e)
		}
	}
	const app = "fixture-unique.exe"
	check(h.SetAllowed(app))
	day := time.Date(2026, 3, 4, 0, 0, 0, 0, time.UTC)
	at := func(n int) time.Time { return day.Add(time.Duration(n) * time.Second) }
	for _, n := range []int{-2, 0, 2, 4} {
		check(h.Tick(app, at(n)))
	}
	h.Break()
	check(h.Tick(app, at(5)))
	check(h.Tick(app, at(20)))
	check(h.Tick("another.exe", at(21)))
	check(h.Close())
	raw, e := os.ReadFile(path)
	check(e)
	if bytes.Contains(raw, []byte(app)) {
		t.Fatal("plaintext")
	}
	h, e = NewHistory(path, key)
	check(e)
	defer h.Close()
	allowed, e := h.Allowed()
	check(e)
	if allowed != app {
		t.Fatal("settings")
	}
	items, e := h.Day(day)
	check(e)
	if len(items) != 4 || items[3].End-items[3].Start != 4000 {
		t.Fatal(items)
	}
	check(h.Delete(items[0].ID))
	check(h.Forget(at(3)))
	items, e = h.Day(day)
	check(e)
	if len(items) != 1 || items[0].End != at(3).UnixMilli() {
		t.Fatal(items)
	}
	check(h.Expire(at(10)))
	items, e = h.Day(day)
	check(e)
	if len(items) > 0 {
		t.Fatal(items)
	}
}
