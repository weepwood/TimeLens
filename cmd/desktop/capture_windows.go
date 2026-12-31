//go:build windows && cgo

package main

import (
	"bytes"
	"context"
	"encoding/base64"
	"encoding/json"
	"errors"
	"golang.org/x/sys/windows"
	"image/png"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strings"
	"syscall"
	"time"
	"timelens/internal/store"
	"unsafe"
)

const imageApps = "notepad.exe,code.exe,mspaint.exe,winword.exe,excel.exe,powerpnt.exe,obsidian.exe,typora.exe,sublime_text.exe,notepad++.exe"

type Region struct{ X, Y, Width, Height int }

func (m Region) valid() bool {
	return m == (Region{}) || m.X >= 0 && m.Y >= 0 && m.X <= 99 && m.Y <= 99 && m.Width >= 1 && m.Height >= 1 && m.Width <= 100-m.X && m.Height <= 100-m.Y
}

type Target struct {
	Handle uintptr
	PID    uint32
}
type request struct {
	Target
	Region
}

func target() Target {
	hwnd, _, _ := fg.Call()
	var pid uint32
	owner.Call(hwnd, uintptr(unsafe.Pointer(&pid)))
	return Target{hwnd, pid}
}

type frameKey struct {
	Size   [2]int
	Shades [64 * 36]byte
	Text   string
}

func fingerprint(s store.Sample) (frameKey, error) {
	var k frameKey
	cfg, e := png.DecodeConfig(bytes.NewReader(s.Image))
	if e != nil || cfg.Width < 10 || cfg.Height < 10 || cfg.Width*cfg.Height > 18000000 || cfg.Width > 6000 || cfg.Height > 6000 {
		return k, errors.New("invalid image")
	}
	img, e := png.Decode(bytes.NewReader(s.Image))
	if e != nil {
		return k, e
	}
	k.Size = [2]int{cfg.Width, cfg.Height}
	k.Text = strings.ToLower(strings.Join(strings.Fields(s.Text), ""))
	for i := range k.Shades {
		var v uint32
		for _, a := range []int{1, 3} {
			for _, b := range []int{1, 3} {
				r, g, blue, _ := img.At((i%64*4+a)*cfg.Width/256, (i/64*4+b)*cfg.Height/144).RGBA()
				v += (r*3 + g*6 + blue) / 10
			}
		}
		k.Shades[i] = byte(v / 1024)
	}
	return k, nil
}
func similar(old, now frameKey) bool {
	if old.Size != now.Size || old.Text != now.Text {
		return false
	}
	var n, total int
	for i, x := range now.Shades {
		d := int(old.Shades[i]) - int(x)
		if d < 0 {
			d = -d
		}
		if d >= 16 {
			n++
		}
		total += d
	}
	return n <= 12 && total < len(now.Shades)*2
}

var blocked = regexp.MustCompile("(?i)密码|口令|验证码|私钥|银行卡|信用卡|身份证|密钥|安全码|password|passcode|one[-_]?time[-_]?code|access[-_]?token|private[-_]?key|api[-_]?key|authorization:|bearer|[0-9]{15,19}|sk-[a-zA-Z0-9_-]{12,}")

func sensitive(s string) bool { return blocked.MatchString(strings.Join(strings.Fields(s), "")) }

type captureState struct {
	app            string
	region         Region
	epoch          uint64
	cancel         context.CancelFunc
	next           time.Time
	last           frameKey
	source         Target
	saved, skipped int
	note           string
}

func (d *Desktop) invalidate() {
	c := &d.cap
	c.epoch++
	if c.cancel != nil {
		c.cancel()
		c.cancel = nil
	}
	c.source = Target{}
	c.last = frameKey{}
	c.next = time.Time{}
}
func (d *Desktop) disable() {
	d.invalidate()
	d.cap.app = ""
	d.cap.note = ""
	d.cap.region = Region{}
	if d.trayReady && d.running && !d.closed {
		trayMode(false)
	}
}
func (d *Desktop) Configure(app string, m Region) error {
	d.mu.Lock()
	defer d.mu.Unlock()
	if app == "" {
		d.disable()
		return nil
	}
	if !d.running || !d.trayReady || !permitted(d.allowed, app) || !permitted(imageApps, app) || !m.valid() {
		return errors.New("需要先开启计时，选择受支持的应用和有效遮挡范围")
	}
	d.invalidate()
	d.cap = captureState{app: app, region: m, epoch: d.cap.epoch, note: "等待目标应用"}
	trayMode(true)
	return nil
}
func (d *Desktop) Search(date, q string, span, before int64) ([]store.Shot, error) {
	d.mu.Lock()
	defer d.mu.Unlock()
	day, e := time.ParseInLocation("2006-01-02", date, time.Local)
	if date == "" {
		day = time.Time{}
		e = nil
	}
	if d.history == nil || e != nil {
		return nil, errors.New("时间轴不可用")
	}
	list, e := d.history.Shots(day, q, span, before)
	if e != nil {
		return nil, errors.New("无法检索，请缩短关键词")
	}
	return list, nil
}
func (d *Desktop) Preview(id int64) (store.Preview, error) {
	d.mu.Lock()
	defer d.mu.Unlock()
	var p store.Preview
	if d.history == nil {
		return p, errors.New("本地库不可用")
	}
	s, e := d.history.Image(id)
	if e != nil {
		return p, errors.New("画面已删除或不可用")
	}
	p.Text = s.Text
	p.Image = "data:image/png;base64," + base64.StdEncoding.EncodeToString(s.Image)
	return p, nil
}

func capture(ctx context.Context, r request, fixture bool) (store.Sample, error) {
	var s store.Sample
	path, e := os.Executable()
	if e != nil {
		return s, e
	}
	args := []string{"--capture"}
	if fixture {
		args = nil
		if r.PID == 2 {
			args = []string{"--second-sample"}
		}
	}
	cmd := exec.CommandContext(ctx, filepath.Join(filepath.Dir(path), "TimeLensProbe.exe"), args...)
	cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: !fixture, CreationFlags: windows.CREATE_NO_WINDOW}
	data, _ := json.Marshal(r)
	cmd.Stdin = bytes.NewReader(data)
	out, e := cmd.Output()
	if e != nil || len(out) > 18<<20 || json.Unmarshal(out, &s) != nil || len(s.Image) > 12<<20 || len(s.Text) > 131072 {
		return s, errors.New("capture failed")
	}
	return s, nil
}
func (d *Desktop) schedule(name string, t Target, now time.Time) {
	c := &d.cap
	if c.app == "" {
		return
	}
	if name != c.app || t.PID == 0 || t.Handle == 0 {
		if c.source != (Target{}) {
			d.invalidate()
		}
		c.note = "等待目标应用"
		return
	}
	if t != c.source {
		d.invalidate()
		c.source = t
	}
	if c.cancel != nil || now.Before(c.next) {
		return
	}
	if used, e := d.history.UsedBytes(); e != nil || used >= 2<<30 {
		d.disable()
		d.cap.note = "达到容量限制，截图已关闭"
		return
	}
	var free uint64
	dir, _ := windows.UTF16PtrFromString(filepath.Dir(d.path))
	if windows.GetDiskFreeSpaceEx(dir, &free, nil, nil) != nil || free < 2<<30 {
		d.pause("空间不足或不可用")
		return
	}
	ctx, cancel := context.WithTimeout(d.ctx, 12*time.Second)
	c.cancel = cancel
	c.next = now.Add(6 * time.Second)
	c.note = "正在识别"
	job := ticket{c.epoch, d.history.Current(), now, request{t, c.region}}
	go func() {
		defer cancel()
		s, e := capture(ctx, job.req, false)
		var k frameKey
		denied := sensitive(s.Text)
		if e == nil && !denied {
			k, e = fingerprint(s)
		}
		d.mu.Lock()
		defer d.mu.Unlock()
		if c.epoch != job.epoch || d.closed {
			return
		}
		c.cancel = nil
		if ctx.Err() != nil || e != nil {
			c.note = "截图未保存，请检查语言包或窗口状态"
			return
		}
		if denied {
			c.note = "已跳过疑似敏感画面"
			return
		}
		if target() != job.req.Target || foreground() != c.app || target() != job.req.Target {
			d.invalidate()
			c.note = "已跳过切换中的窗口"
			return
		}
		d.commit(job, s, k)
	}()
}

type ticket struct {
	epoch uint64
	span  int64
	at    time.Time
	req   request
}

func (d *Desktop) commit(j ticket, s store.Sample, k frameKey) {
	c := &d.cap
	if d.closed || !d.running || c.app == "" || j.epoch != c.epoch || j.req.Target != c.source || d.history == nil || j.span == 0 || j.span != d.history.Current() || sensitive(s.Text) {
		return
	}
	if similar(c.last, k) {
		c.skipped++
		c.note = "已跳过相似画面"
		return
	}
	if e := d.history.SaveShot(j.span, j.at, s); e != nil {
		d.pause("保存画面失败，已暂停")
		return
	}
	c.last = k
	c.saved++
	c.note = "已保存关键帧"
}
