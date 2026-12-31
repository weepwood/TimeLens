//go:build windows && cgo

package main

import (
	"os"
	"os/exec"
	"path/filepath"

	"testing"
	"time"
	"timelens/internal/store"
	"unsafe"
)

func TestConsent(t *testing.T) {
	ok, e := normalize("Code.exe,code.exe，NOTEPAD.EXE")
	if e != nil || ok != "code.exe,notepad.exe" || permitted(ok, "other.exe") || permitted(ok, "") {
		t.Fatal(ok, e)
	}
	for _, s := range []string{"*.exe", "TimeLensDesktop.exe", "c:/app.exe"} {
		if _, e = normalize(s); e == nil {
			t.Fatal(s)
		}
	}
	d := Desktop{smoke: true}
	if e = d.initDB(); e != nil {
		t.Fatal(e)
	}
	defer d.shutdown(nil)
	if d.Action("start", "", 0) == nil {
		t.Fatal("started without consent")
	}
	if d.Action("save", "code.exe", 0) != nil || d.running {
		t.Fatal("settings")
	}
	if d.Action("start", "", 0) != nil || !d.running {
		t.Fatal("start")
	}
	if d.Action("pause", "", 0) != nil || d.running {
		t.Fatal("pause")
	}
}

// Only inspect the foreground PID until the synthetic child is in focus.
// Test the OS process adapter separately from the user's idle timeout.
func TestForegroundFixture(t *testing.T) {
	if os.Getenv("TIMELENS_LIVE_TEST") != "1" {
		t.Skip("interactive session required")
	}
	p := exec.Command("../../build/TimeLensProbe.exe", "--activity-fixture")
	p.Stdout = os.Stdout
	if e := p.Start(); e != nil {
		t.Fatal(e)
	}
	defer func() { p.Process.Kill(); p.Wait() }()
	h, e := store.NewHistory(filepath.Join(t.TempDir(), "test.db"), make([]byte, 32))
	if e != nil {
		t.Fatal(e)
	}
	defer h.Close()
	start := time.Now()
	t.Log("fixture expected pid", p.Process.Pid)
	focused := false
	count := 0
	for time.Since(start) < 50*time.Second {
		time.Sleep(300 * time.Millisecond)
		if foregroundPID() == uint32(p.Process.Pid) {
			focused = true
		}
		if foregroundPID() == uint32(p.Process.Pid) && foregroundName() == "timelensprobe.exe" {
			count++
			if count > 6 {
				break
			}
			if e = h.Tick("timelensprobe.exe", time.Now()); e != nil {
				t.Fatal(e)
			}
		}
	}
	t.Log("focused", focused)
	items, e := h.Day(start)
	if e != nil || len(items) != 1 || items[0].End-items[0].Start < 1000 {
		t.Fatalf("fixture lost focus: %v %v", e, items)
	}
	t.Log("foreground fixture duration ms", items[0].End-items[0].Start)
}
func foregroundPID() uint32 {
	hwnd, _, _ := fg.Call()
	var pid uint32
	owner.Call(hwnd, uintptr(unsafe.Pointer(&pid)))
	return pid
}
