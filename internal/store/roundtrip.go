//go:build cgo

package store

import (
	"bytes"
	"errors"
	"fmt"
	"image/png"
	"os"
	"path/filepath"
)

func RoundTrip(key []byte, s Sample) (err error) {
	if len(s.Image) > 4<<20 || len(s.Text) > 32768 {
		return errors.New("oversized report")
	}
	cfg, e := png.DecodeConfig(bytes.NewReader(s.Image))
	if e != nil || cfg.Width < 100 || cfg.Width > 4096 || cfg.Height > 4096 {
		return errors.New("invalid frame")
	}
	if _, e = png.Decode(bytes.NewReader(s.Image)); e != nil {
		return e
	}
	dir, e := os.MkdirTemp("", "timelens-test-")
	if e != nil {
		return e
	}
	defer func() { err = errors.Join(err, os.RemoveAll(dir)) }()
	path := filepath.Join(dir, "frame.db")
	db, e := open(path, key)
	if e != nil {
		return e
	}
	defer db.Close()
	_, e = db.Exec(`PRAGMA temp_store=MEMORY;
 CREATE TABLE frames(id INTEGER PRIMARY KEY, ocr TEXT, image BLOB);
 CREATE VIRTUAL TABLE words USING fts5(tokens);
 CREATE TRIGGER clear_words AFTER DELETE ON frames BEGIN DELETE FROM words WHERE rowid=old.id; END;`)
	if e != nil {
		return e
	}
	tx, e := db.Begin()
	if e != nil {
		return e
	}
	defer tx.Rollback()
	if _, e = tx.Exec("INSERT INTO frames VALUES(1,?,?)", s.Text, s.Image); e != nil {
		return e
	}
	if _, e = tx.Exec("INSERT INTO words(rowid,tokens) VALUES(1,?)", terms(s.Text)); e != nil {
		return e
	}
	if e = tx.Commit(); e != nil {
		return e
	}
	if e = db.Close(); e != nil {
		return e
	}
	raw, e := os.ReadFile(path)
	if e != nil {
		return e
	}
	if bytes.Contains(raw, s.Image[:16]) || bytes.Contains(raw, []byte("时光")) || bytes.Contains(raw, []byte("TIMELENS")) {
		return errors.New("plaintext detected")
	}
	db, e = open(path, key)
	if e != nil {
		return e
	}
	defer db.Close()
	for _, q := range []string{"TIMELENS", "时光", "光机", "时光 AND TIMELENS"} {
		var got []byte
		var text string
		e = db.QueryRow("SELECT ocr,image FROM frames JOIN words ON frames.id=words.rowid WHERE words MATCH ?", q).Scan(&text, &got)
		if e != nil || !bytes.Equal(s.Image, got) || text != s.Text {
			return fmt.Errorf("retrieval failed: %s (%v)", q, e)
		}
	}
	if _, e = db.Exec("DELETE FROM frames"); e != nil {
		return e
	}
	var n int
	if e = db.QueryRow("SELECT (SELECT count(*) FROM frames)+(SELECT count(*) FROM words)+(SELECT count(*) FROM words WHERE words MATCH '时光')").Scan(&n); e != nil || n != 0 {
		return errors.New("delete failed")
	}
	return nil
}
