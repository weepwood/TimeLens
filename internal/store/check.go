//go:build cgo

package store

import (
	"bytes"
	"crypto/rand"
	"database/sql"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"path/filepath"

	sqlite3 "github.com/mutecomm/go-sqlcipher/v4"
)

func open(path string, key []byte) (*sql.DB, error) {
	if len(key) != 32 {
		return nil, errors.New("32 byte key required")
	}
	db, err := sql.Open("sqlite3", path+"?_pragma_key=x'"+hex.EncodeToString(key)+"'")
	if err != nil {
		return nil, err
	}
	db.SetMaxOpenConns(1)
	var version string
	if err = db.QueryRow("PRAGMA cipher_version").Scan(&version); err != nil || version == "" {
		db.Close()
		if err == nil {
			return nil, errors.New("missing cipher version")
		}
		return nil, fmt.Errorf("SQLCipher required: %w", err)
	}
	return db, nil
}

// Check exercises a disposable encrypted index. Only synthetic tokens enter it.
func Check(key []byte) (err error) {
	dir, err := os.MkdirTemp("", "timelens-m0-")
	if err != nil {
		return err
	}
	defer func() { err = errors.Join(err, os.RemoveAll(dir)) }()
	path := filepath.Join(dir, "check.db")
	db, err := open(path, key)
	if err != nil {
		return err
	}
	defer db.Close()
	const marker = "TIMELENS_MARKER_7429"
	_, err = db.Exec("PRAGMA temp_store=MEMORY; CREATE VIRTUAL TABLE docs USING fts5(body); INSERT INTO docs VALUES(?)", marker+" Go 时光 光机")
	if err != nil {
		return err
	}
	if err = db.Close(); err != nil {
		return err
	}
	raw, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	if len(raw) < 512 || bytes.HasPrefix(raw, []byte("SQLite format")) || bytes.Contains(raw, []byte(marker)) {
		return errors.New("unexpected database bytes")
	}
	wrong := make([]byte, 32)
	if _, err = rand.Read(wrong); err != nil {
		return err
	}
	bad, err := open(path, wrong)
	var n int
	if err == nil {
		err = bad.QueryRow("SELECT count(*) FROM sqlite_master").Scan(&n)
		bad.Close()
	}
	var sqlErr sqlite3.Error
	if !errors.As(err, &sqlErr) || sqlErr.Code != sqlite3.ErrNotADB {
		return fmt.Errorf("unexpected wrong-key result: %v", err)
	}
	db, err = open(path, key)
	if err != nil {
		return err
	}
	defer db.Close()
	check := func(want int) error {
		for _, q := range []string{"Go", "时光", "光机"} {
			if e := db.QueryRow("SELECT count(*) FROM docs WHERE docs MATCH ?", q).Scan(&n); e != nil {
				return e
			}
			if n != want {
				return fmt.Errorf("fts count %d, want %d", n, want)
			}
		}
		return nil
	}
	if err = check(1); err != nil {
		return err
	}
	if _, err = db.Exec("DELETE FROM docs"); err != nil {
		return err
	}
	return check(0)
}
