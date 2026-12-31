//go:build cgo

package store

import (
	"errors"
	"strings"
	"time"
	"unicode"
)

type Shot struct {
	ID, Span, At int64
	App, Excerpt string
}
type Preview struct{ Text, Image string }

func (h *History) Current() int64 { return h.lastID }
func (h *History) UsedBytes() (int64, error) {
	var pages, free, size int64
	for pragma, p := range map[string]*int64{"page_count": &pages, "freelist_count": &free, "page_size": &size} {
		if err := h.db.QueryRow("PRAGMA " + pragma).Scan(p); err != nil {
			return 0, err
		}
	}
	return (pages - free) * size, nil
}
func (h *History) SaveShot(span int64, at time.Time, s Sample) error {
	if span == 0 || span != h.lastID || len(s.Image) == 0 || len(s.Image) > 12<<20 || len(s.Text) > 131072 {
		return errors.New("invalid sample")
	}
	tx, e := h.db.Begin()
	if e != nil {
		return e
	}
	defer tx.Rollback()
	r, e := tx.Exec("INSERT INTO shots(span,at,ocr,png) VALUES(?,?,?,?)", span, at.UnixMilli(), s.Text, s.Image)
	if e != nil {
		return e
	}
	id, e := r.LastInsertId()
	if e != nil {
		return e
	}
	if _, e = tx.Exec("INSERT INTO shotfts(rowid,words) VALUES(?,?)", id, terms(s.Text)); e != nil {
		return e
	}
	return tx.Commit()
}
func (h *History) Shots(day time.Time, q string, span, before int64) ([]Shot, error) {
	result := []Shot{}
	args := []any{day.UnixMilli(), day.AddDate(0, 0, 1).UnixMilli()}
	if day.IsZero() {
		args = []any{int64(0), int64(1 << 62)}
	}
	sql := "SELECT f.id,f.span,f.at,s.app,substr(f.ocr,1,90) FROM shots f JOIN spans s ON f.span=s.id WHERE f.at>=? AND f.at<?"
	if before > 0 {
		sql += " AND f.id<?"
		args = append(args, before)
	}
	if span > 0 {
		sql += " AND f.span=?"
		args = append(args, span)
	}
	if q = strings.TrimSpace(q); q != "" {
		if len([]rune(q)) > 100 {
			return nil, errors.New("query too long")
		}
		var tokens []string
		for _, word := range strings.Fields(q) {
			runes := []rune(word)
			if len(runes) == 1 && unicode.Is(unicode.Han, runes[0]) {
				sql += " AND instr(f.ocr,?)>0"
				args = append(args, word)
				continue
			}
			for _, token := range strings.Fields(terms(word)) {
				tokens = append(tokens, "\""+token+"\"*")
			}
		}
		if len(tokens) > 0 {
			sql += " AND f.id IN (SELECT rowid FROM shotfts WHERE shotfts MATCH ?)"
			args = append(args, strings.Join(tokens, " AND "))
		} else if !strings.Contains(sql, "instr(") {
			return result, nil
		}
	}
	rows, e := h.db.Query(sql+" ORDER BY f.id DESC LIMIT 101", args...)
	if e != nil {
		return nil, e
	}
	defer rows.Close()
	for rows.Next() {
		var v Shot
		if e = rows.Scan(&v.ID, &v.Span, &v.At, &v.App, &v.Excerpt); e != nil {
			return nil, e
		}
		result = append(result, v)
	}
	return result, rows.Err()
}
func (h *History) Image(id int64) (s Sample, e error) {
	e = h.db.QueryRow("SELECT ocr,png FROM shots WHERE id=?", id).Scan(&s.Text, &s.Image)
	return
}
func (h *History) RemoveShot(id int64) error {
	_, e := h.db.Exec("DELETE FROM shots WHERE id=?", id)
	return e
}
