//go:build windows && cgo

package main

import (
	"os"
	"testing"
	"unsafe"
)

func TestSessionStatus(t *testing.T) {
	if os.Getenv("TIMELENS_FRAME_TEST") != "1" {
		t.Skip("interactive only")
	}
	last := [2]uint32{8, 0}
	lastInput.Call(uintptr(unsafe.Pointer(&last[0])))
	now, _, _ := ticks.Call()
	t.Log("unlocked", unlocked(), "idle", uint32(now)-last[1] > 120000, "foreground present", target().PID != 0)
}
