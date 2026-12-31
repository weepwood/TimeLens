//go:build cgo

package store

import (
	"database/sql"
	"errors"
	"time"
)

// History is owned by the desktop coordinator under its lock. A new session
// never resumes the previous segment after pause, sleep, or restart.
type History struct {
	db             *sql.DB
	lastID, lastMS int64
	lastApp        string
}
type Span struct {
	ID         int64
	App        string
	Start, End int64
	Frames     int
}

func NewHistory(path string, key []byte) (*History, error) {
	db, e := open(path, key)
	if e != nil {
		return nil, e
	}
	_, e = db.Exec(`PRAGMA temp_store=MEMORY;
 PRAGMA foreign_keys=ON;
 PRAGMA busy_timeout=1500;
 PRAGMA secure_delete=ON;
 CREATE TABLE IF NOT EXISTS spans(id INTEGER PRIMARY KEY AUTOINCREMENT,app TEXT NOT NULL,start INTEGER NOT NULL,stop INTEGER NOT NULL CHECK(stop>=start));
 CREATE INDEX IF NOT EXISTS span_range ON spans(stop);
 CREATE TABLE IF NOT EXISTS settings(id INTEGER PRIMARY KEY CHECK(id=1),allowed TEXT NOT NULL);
 CREATE TABLE IF NOT EXISTS shots(id INTEGER PRIMARY KEY AUTOINCREMENT,span INTEGER NOT NULL REFERENCES spans(id) ON DELETE CASCADE, at INTEGER NOT NULL,ocr TEXT NOT NULL,png BLOB NOT NULL);
 CREATE INDEX IF NOT EXISTS shots_time ON shots(at);
 CREATE INDEX IF NOT EXISTS shots_span ON shots(span);
 CREATE VIRTUAL TABLE IF NOT EXISTS shotfts USING fts5(words);
 CREATE TRIGGER IF NOT EXISTS remove_index AFTER DELETE ON shots BEGIN DELETE FROM shotfts WHERE rowid=OLD.id; END;
 CREATE TRIGGER IF NOT EXISTS remove_shots BEFORE DELETE ON spans BEGIN DELETE FROM shots WHERE span=OLD.id; END;`)
	if e != nil {
		db.Close()
		return nil, e
	}
	return &History{db: db}, nil
}
func (h *History) Close() error { return h.db.Close() }
func (h *History) Allowed() (string, error) {
	var s string
	e := h.db.QueryRow("SELECT allowed FROM settings WHERE id=1").Scan(&s)
	if errors.Is(e, sql.ErrNoRows) {
		return "", nil
	}
	return s, e
}
func (h *History) SetAllowed(s string) error {
	_, e := h.db.Exec("INSERT OR REPLACE INTO settings VALUES(1,?)", s)
	h.Break()
	return e
}
func (h *History) Break() { h.lastID = 0; h.lastApp = "" }
func (h *History) Tick(app string, now time.Time) error {
	if app == "" {
		h.Break()
		return nil
	}
	ms := now.UnixMilli()
	if h.lastID != 0 && app == h.lastApp && ms >= h.lastMS && ms-h.lastMS <= 5000 {
		if _, e := h.db.Exec("UPDATE spans SET stop=? WHERE id=?", ms, h.lastID); e != nil {
			return e
		}
	} else {
		r, e := h.db.Exec("INSERT INTO spans(app,start,stop) VALUES(?,?,?)", app, ms, ms)
		if e != nil {
			return e
		}
		h.lastID, e = r.LastInsertId()
		if e != nil {
			return e
		}
	}
	h.lastApp = app
	h.lastMS = ms
	return nil
}
func (h *History) Day(day time.Time) ([]Span, error) {
	lo := day.UnixMilli()
	hi := day.AddDate(0, 0, 1).UnixMilli()
	rows, e := h.db.Query("SELECT id,app,max(start,?),min(stop,?),(SELECT count(*) FROM shots WHERE span=spans.id AND at>=? AND at<?) FROM spans WHERE stop>=? AND start<? ORDER BY start DESC,id DESC", lo, hi, lo, hi, lo, hi)
	if e != nil {
		return nil, e
	}
	defer rows.Close()
	items := []Span{}
	for rows.Next() {
		var s Span
		if e = rows.Scan(&s.ID, &s.App, &s.Start, &s.End, &s.Frames); e != nil {
			return nil, e
		}
		items = append(items, s)
	}
	return items, rows.Err()
}
func (h *History) Delete(id int64) error {
	h.Break()
	_, e := h.db.Exec("DELETE FROM spans WHERE id=?", id)
	return e
}
func (h *History) Forget(since time.Time) error {
	h.Break()
	t := since.UnixMilli()
	tx, e := h.db.Begin()
	if e != nil {
		return e
	}
	defer tx.Rollback()
	if _, e = tx.Exec("DELETE FROM shots WHERE at>=?", t); e != nil {
		return e
	}
	if _, e = tx.Exec("DELETE FROM spans WHERE start>=?", t); e != nil {
		return e
	}
	if _, e = tx.Exec("UPDATE spans SET stop=? WHERE stop>?", t, t); e != nil {
		return e
	}
	return tx.Commit()
}
func (h *History) Expire(before time.Time) error {
	tx, e := h.db.Begin()
	if e != nil {
		return e
	}
	defer tx.Rollback()
	if _, e = tx.Exec("DELETE FROM shots WHERE at<?", before.UnixMilli()); e != nil {
		return e
	}
	if _, e = tx.Exec("DELETE FROM spans WHERE stop<?", before.UnixMilli()); e != nil {
		return e
	}
	return tx.Commit()
}
