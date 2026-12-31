//go:build windows && cgo

package main

import (
	"bytes"
	"encoding/binary"
	"github.com/energye/systray"
	wr "github.com/wailsapp/wails/v2/pkg/runtime"
	"golang.org/x/sys/windows"
	"image"
	"image/color"
	"image/png"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"unsafe"
)

var user = windows.NewLazySystemDLL("user32.dll")
var fg = user.NewProc("GetForegroundWindow")
var owner = user.NewProc("GetWindowThreadProcessId")
var lastInput = user.NewProc("GetLastInputInfo")
var ticks = windows.NewLazySystemDLL("kernel32.dll").NewProc("GetTickCount")
var desktop = user.NewProc("OpenInputDesktop")
var closeDesk = user.NewProc("CloseDesktop")
var info = user.NewProc("GetUserObjectInformationW")

func unlocked() bool {
	// Read only a process basename. Skip secure or unknown input desktops.
	desk, _, _ := desktop.Call(0, 0, 1)
	if desk == 0 {
		return false
	}
	defer closeDesk.Call(desk)
	var buf [128]uint16
	var need uint32
	if ok, _, _ := info.Call(desk, 2, uintptr(unsafe.Pointer(&buf[0])), uintptr(len(buf)*2), uintptr(unsafe.Pointer(&need))); ok == 0 || !strings.EqualFold(windows.UTF16ToString(buf[:]), "default") {
		return false
	}
	return true
}
func foreground() string {
	if !unlocked() {
		return ""
	}
	last := [2]uint32{8, 0}
	if ok, _, _ := lastInput.Call(uintptr(unsafe.Pointer(&last[0]))); ok == 0 {
		return ""
	}
	now, _, _ := ticks.Call()
	if uint32(now)-last[1] >= 120000 {
		return ""
	}
	return foregroundName()
}
func foregroundName() string {
	hwnd, _, _ := fg.Call()
	if hwnd == 0 {
		return ""
	}
	var pid uint32
	owner.Call(hwnd, uintptr(unsafe.Pointer(&pid)))
	if pid == 0 || pid == uint32(os.Getpid()) {
		return ""
	}
	h, e := windows.OpenProcess(windows.PROCESS_QUERY_LIMITED_INFORMATION, false, pid)
	if e != nil {
		return ""
	}
	defer windows.CloseHandle(h)
	b := make([]uint16, 1024)
	n := uint32(len(b))
	if windows.QueryFullProcessImageName(h, 0, &b[0], &n) != nil {
		return ""
	}
	if check, _, _ := fg.Call(); check != hwnd {
		return ""
	}
	return strings.ToLower(filepath.Base(windows.UTF16ToString(b[:n])))
}
func trayMode(images bool) {
	if images {
		systray.SetIcon(trayIcon(true, true))
		systray.SetTooltip("TimeLens · 截图已授权，右键可关闭")
	} else {
		systray.SetIcon(trayIcon(true))
		systray.SetTooltip("TimeLens · 仅计时")
	}
}
func trayIcon(active bool, images ...bool) []byte {
	img := image.NewNRGBA(image.Rect(0, 0, 32, 32))
	c := color.NRGBA{144, 158, 183, 255}
	if active {
		c = color.NRGBA{39, 218, 165, 255}
	}
	if len(images) > 0 && images[0] {
		c = color.NRGBA{255, 152, 56, 255}
	}
	for y := 0; y < 32; y++ {
		for x := 0; x < 32; x++ {
			r := (x-16)*(x-16) + (y-16)*(y-16)
			if r <= 225 && (r > 120 || r < 35) {
				img.Set(x, y, c)
			}
		}
	}
	var p bytes.Buffer
	png.Encode(&p, img)
	header := []byte{0, 0, 1, 0, 1, 0, 32, 32, 0, 0, 1, 0, 32, 0, 0, 0, 0, 0, 22, 0, 0, 0}
	binary.LittleEndian.PutUint32(header[14:], uint32(p.Len()))
	return append(header, p.Bytes()...)
}
func (d *Desktop) show() {
	d.mu.Lock()
	ctx := d.ctx
	d.mu.Unlock()
	if ctx != nil {
		wr.WindowShow(ctx)
		wr.WindowUnminimise(ctx)
	}
}
func (d *Desktop) tray() {
	runtime.LockOSThread()
	defer runtime.UnlockOSThread()
	systray.Run(func() {
		systray.SetOnClick(func(systray.IMenu) { d.show() })
		systray.SetOnRClick(func(m systray.IMenu) { m.ShowMenu() })
		systray.CreateMenu()
		systray.AddMenuItem("打开时间轴", "").Click(d.show)
		systray.AddMenuItem("暂停记录", "").Click(func() { d.Action("pause", "", 0) })
		systray.AddMenuItem("关闭截图", "").Click(func() { d.Configure("", Region{}) })
		systray.AddMenuItem("忘记最近 5 分钟", "").Click(func() { d.Action("forget", "", 0) })
		systray.AddMenuItem("退出", "").Click(func() { d.Action("pause", "", 0); wr.Quit(d.ctx) })
		d.mu.Lock()
		defer d.mu.Unlock()
		d.trayReady = true
		systray.SetIcon(trayIcon(d.running))
		systray.SetTooltip("TimeLens · " + d.status)
	}, func() {})
}
