//go:build cgo

package store

import (
	"bytes"
	"fmt"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestFramesRecoveryAndRemoval(t *testing.T) {
	dir := t.TempDir()
	path := filepath.Join(dir, "legacy.db")
	key := bytes.Repeat([]byte{8}, 32)
	check := func(e error) {
		t.Helper()
		if e != nil {
			t.Fatal(e)
		}
	}
	// An M1 database exists before the frame schema is introduced.
	db, e := open(path, key)
	check(e)
	_, e = db.Exec("CREATE TABLE settings(id INTEGER PRIMARY KEY,allowed TEXT);INSERT INTO settings VALUES(1,'code.exe');CREATE TABLE spans(id INTEGER PRIMARY KEY AUTOINCREMENT,app TEXT NOT NULL,start INTEGER NOT NULL,stop INTEGER NOT NULL);INSERT INTO spans VALUES(1,'code.exe',1,2)")
	check(e)
	check(db.Close())
	h, e := NewHistory(path, key)
	check(e)
	value, e := h.Allowed()
	check(e)
	if value != "code.exe" {
		t.Fatal(value)
	}
	base := time.Date(2026, 4, 1, 10, 0, 0, 0, time.UTC)
	at := func(n int) time.Time { return base.Add(time.Duration(n) * time.Second) }
	for i := 0; i < 125; i++ {
		check(h.Tick("code.exe", at(i)))
		check(h.SaveShot(h.Current(), at(i), Sample{Image: []byte("IMAGE_MARKER_TL"), Text: fmt.Sprintf("UNIQUE_TL_MARKER %d Go 时 光 机", i)}))
	}
	span := h.Current()
	check(h.Close())
	raw, e := os.ReadFile(path)
	check(e)
	for _, m := range []string{"IMAGE_MARKER_TL", "UNIQUE_TL_MARKER", "时光", "code.exe"} {
		if bytes.Contains(raw, []byte(m)) {
			t.Fatal("plaintext", m)
		}
	}
	h, e = NewHistory(path, key)
	check(e)
	defer h.Close()
	run := func(q string, limit int, before int64) []Shot {
		items, e := h.Shots(time.Time{}, q, span, before)
		check(e)
		if len(items) != limit {
			t.Fatalf("%q: got %d want %d", q, len(items), limit)
		}
		return items
	}
	first := run("Go 时光机", 101, 0)
	run("Go", 25, first[99].ID)
	run("光", 101, 0)
	run(" \" ) * ", 0, 0)
	_, e = h.Image(first[0].ID)
	check(e)
	check(h.RemoveShot(first[0].ID))
	if _, e = h.Image(first[0].ID); e == nil {
		t.Fatal("old id accessible")
	}
	check(h.Forget(at(90)))
	run("时光", 90, 0)
	check(h.Expire(at(60)))
	run("时光", 30, 0)
	check(h.Delete(span))
	run("Go", 0, 0)
	var n int
	check(h.db.QueryRow("SELECT (SELECT count(*) FROM shotfts WHERE shotfts MATCH 'Go')+(SELECT count(*) FROM shots)").Scan(&n))
	if n != 0 {
		t.Fatal("orphaned data")
	}
}

func TestFrameRollback(t *testing.T) {
	h, e := NewHistory(filepath.Join(t.TempDir(), "db"), make([]byte, 32))
	if e != nil {
		t.Fatal(e)
	}
	defer h.Close()
	now := time.Now()
	if e = h.Tick("code.exe", now); e != nil {
		t.Fatal(e)
	}
	if _, e = h.db.Exec("DROP TABLE shotfts"); e != nil {
		t.Fatal(e)
	}
	if e = h.SaveShot(h.Current(), now, Sample{Text: "example", Image: []byte("fixture")}); e == nil {
		t.Fatal("index failure ignored")
	}
	var n int
	if e = h.db.QueryRow("SELECT count(*) FROM shots").Scan(&n); e != nil || n != 0 {
		t.Fatal("partial write", e, n)
	}
}
