//go:build windows && cgo

package main

import (
	"bytes"
	"context"
	"image/png"
	"os"
	"os/exec"
	"strings"
	"testing"
	"time"
	"timelens/internal/store"
)

func TestPrivacyBarrier(t *testing.T) {
	d := Desktop{smoke: true}
	if e := d.initDB(); e != nil {
		t.Fatal(e)
	}
	defer d.shutdown(nil)
	now := time.Now()
	day := time.Date(now.Year(), now.Month(), now.Day(), 0, 0, 0, 0, now.Location())
	if d.Configure("code.exe", Region{}) == nil {
		t.Fatal("permission")
	}
	for _, op := range []string{"pause", "forget", "clear", "delete", "save", "remove"} {
		d.allowed = "code.exe"
		d.running = true
		d.cap.app = d.allowed
		if e := d.history.Tick(d.allowed, now); e != nil {
			t.Fatal(e)
		}
		j := ticket{epoch: d.cap.epoch, span: d.history.Current(), at: now}
		s := store.Sample{Image: []byte("test"), Text: "password: demo"}
		k := frameKey{Size: [2]int{1, 1}}
		d.commit(j, s, k)
		if e := d.Action(op, "code.exe", j.span); e != nil {
			t.Fatal(e)
		}
		// An old worker finishes after the user restarts the recorder.
		d.running = true
		d.cap.app = "code.exe"
		s.Text = "sample"
		d.commit(j, s, k)
		a, e := d.history.Shots(day, "", 0, 0)
		if e != nil || len(a) > 0 {
			t.Fatal(op, a, e)
		}
	}
	for _, s := range []string{"验 证 码", "Pass word", "4111 1111 1111 1111", "API_KEY"} {
		if !sensitive(s) {
			t.Fatal(s)
		}
	}
	if similar(frameKey{Text: "A"}, frameKey{Text: "B"}) {
		t.Fatal("lost text change")
	}
	var a, b frameKey
	b.Shades[0] = 255
	if !similar(a, b) {
		t.Fatal("cursor jitter")
	}
	for i := 0; i < 50; i++ {
		b.Shades[i] = 255
	}
	if similar(a, b) {
		t.Fatal("scene change")
	}
	if (Region{99, 99, 2, 2}).valid() || !(Region{0, 0, 100, 30}).valid() {
		t.Fatal("invalid mask")
	}
}
func TestNativeImage(t *testing.T) {
	if os.Getenv("TIMELENS_FRAME_TEST") != "1" {
		t.Skip("requires a visible sample window and test binary next to probe")
	}
	p := exec.Command("../../build/TimeLensProbe.exe", "--activity-fixture")
	if e := p.Start(); e != nil {
		t.Fatal(e)
	}
	defer func() { p.Process.Kill(); p.Wait() }()
	deadline := time.Now().Add(48 * time.Second)
	for target().PID != uint32(p.Process.Pid) && time.Now().Before(deadline) {
		time.Sleep(150 * time.Millisecond)
	}
	time.Sleep(400 * time.Millisecond)
	choice := target()
	if choice.PID != uint32(p.Process.Pid) || foreground() != "timelensprobe.exe" {
		t.Fatal("fixture not active")
	}
	ctx, cancel := context.WithTimeout(context.Background(), 20*time.Second)
	defer cancel()
	d := Desktop{smoke: true, ctx: ctx, running: true}
	if e := d.initDB(); e != nil {
		t.Fatal(e)
	}
	defer d.shutdown(nil)
	d.cap.app = "timelensprobe.exe"
	for i := 0; i < 2; i++ {
		now := time.Now()
		d.mu.Lock()
		if e := d.history.Tick(d.cap.app, now); e != nil {
			d.mu.Unlock()
			t.Fatal(e)
		}
		d.cap.next = time.Time{}
		d.schedule(d.cap.app, choice, now)
		d.mu.Unlock()
		for {
			time.Sleep(100 * time.Millisecond)
			d.mu.Lock()
			waiting := d.cap.cancel != nil
			d.mu.Unlock()
			if !waiting {
				break
			}
		}
	}
	if d.cap.saved != 1 || d.cap.skipped != 1 {
		t.Fatalf("expected 1/1 got %d/%d %s", d.cap.saved, d.cap.skipped, d.cap.note)
	}
	list, e := d.Search("", "TIMELENS 时光机", 0, 0)
	if e != nil || len(list) != 1 {
		t.Fatal("search", e, len(list))
	}
	view, e := d.Preview(list[0].ID)
	if e != nil || !strings.HasPrefix(view.Image, "data:image/png") {
		t.Fatal("preview", e)
	}
	masked, e := capture(ctx, request{choice, Region{0, 0, 100, 100}}, false)
	if e != nil {
		t.Fatal("mask", e)
	}
	img, e := png.Decode(bytes.NewReader(masked.Image))
	if e != nil {
		t.Fatal(e)
	}
	r, g, b, _ := img.At(90, 76).RGBA()
	if r+g+b != 0 || strings.Contains(masked.Text, "TIMELENS") {
		t.Fatal("mask leak")
	}
	if e = d.Action("remove", "", list[0].ID); e != nil {
		t.Fatal(e)
	}
	if _, e = d.Preview(list[0].ID); e == nil {
		t.Fatal("preview survived deletion")
	}
	t.Log("foreground, native capture x2, dedup, combined query, replay, pre-OCR mask, deletion PASS")
}
