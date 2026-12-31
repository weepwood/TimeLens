//go:build windows && cgo

package main

import (
	"context"
	"crypto/rand"
	"embed"
	"encoding/hex"
	"errors"
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"sync"
	"time"

	"github.com/energye/systray"
	"github.com/wailsapp/wails/v2"
	"github.com/wailsapp/wails/v2/pkg/options"
	"github.com/wailsapp/wails/v2/pkg/options/assetserver"
	wr "github.com/wailsapp/wails/v2/pkg/runtime"
	"github.com/zalando/go-keyring"
	"timelens/internal/store"
)

//go:embed ui/*
var assets embed.FS

type Desktop struct {
	cap                    captureState
	revision               int
	mu                     sync.Mutex
	history                *store.History
	ctx                    context.Context
	path                   string
	allowed                string
	running, smoke, closed bool
	status                 string
	trayReady              bool
}
type View struct {
	Revision, Saved, Skipped  int
	ImageApp, Note, Supported string
	Rows                      []store.Span
	Allowed, Status           string
	Active, Smoke             bool
	Bytes                     int64
}

func (d *Desktop) initDB() error {
	if d.smoke {
		dir, e := os.MkdirTemp("", "tl-demo-")
		if e != nil {
			return e
		}
		d.path = filepath.Join(dir, "sample.db")
		d.history, e = store.NewHistory(d.path, make([]byte, 32))
		return e
	}
	root := os.Getenv("LOCALAPPDATA")
	if root == "" {
		return errors.New("missing local storage")
	}
	dir := filepath.Join(root, "TimeLens")
	if e := os.MkdirAll(dir, 0700); e != nil {
		return e
	}
	d.path = filepath.Join(dir, "activity.db")
	const svc = "TimeLens-M1"
	secret, e := keyring.Get(svc, "activity")
	if errors.Is(e, keyring.ErrNotFound) {
		if _, check := os.Stat(d.path); !os.IsNotExist(check) {
			return errors.New("existing database has no key")
		}
		b := make([]byte, 32)
		if _, e = rand.Read(b); e != nil {
			return e
		}
		secret = hex.EncodeToString(b)
		if e = keyring.Set(svc, "activity", secret); e != nil {
			return e
		}
	} else if e != nil {
		return e
	}
	key, e := hex.DecodeString(secret)
	if e != nil {
		return e
	}
	d.history, e = store.NewHistory(d.path, key)
	return e
}
func (d *Desktop) startup(ctx context.Context) {
	d.mu.Lock()
	d.ctx = ctx
	d.status = "已暂停"
	if err := d.initDB(); err != nil {
		d.status = "加密库不可用，已停止"
		d.mu.Unlock()
		return
	}
	var e error
	d.allowed, e = d.history.Allowed()
	if e != nil || d.history.Expire(time.Now().AddDate(0, 0, -14)) != nil {
		d.history.Close()
		d.history = nil
		d.status = "读取失败，已停止"
		d.mu.Unlock()
		return
	}
	d.mu.Unlock()
	go d.tray()
	go func() {
		t := time.NewTicker(2 * time.Second)
		defer t.Stop()
		nextClean := time.Now().Add(time.Hour)
		last := time.Now()
		for {
			select {
			case <-ctx.Done():
				return
			case <-t.C:
				d.mu.Lock()
				if d.closed {
					d.mu.Unlock()
					return
				}
				now := time.Now()
				if now.After(nextClean) {
					if d.history.Expire(now.AddDate(0, 0, -14)) != nil {
						d.pause("清理失败，已暂停")
					}
					nextClean = now.Add(time.Hour)
					d.revision++
				}
				if d.running && !d.smoke && (!unlocked() || now.UnixMilli()-last.UnixMilli() > 15000 || now.Before(last)) {
					d.pause("会话已中断，请重新开启")
				}
				last = now
				if d.running {
					name := ""
					var t Target
					if d.smoke {
						name = "sample.exe"
					} else {
						t = target()
						name = foreground()
						if t != target() {
							name = ""
						}
					}
					if !permitted(d.allowed, name) {
						name = ""
					}
					if name == "" {
						d.status = "等待所选应用"
					} else {
						d.status = "正在记录 · " + name
					}
					if e := d.history.Tick(name, now); e != nil {
						d.pause("写入失败，已暂停")
					} else if !d.smoke {
						d.schedule(name, t, now)
					}
				}
				d.mu.Unlock()
			}
		}
	}()
}
func (d *Desktop) shutdown(context.Context) {
	d.mu.Lock()
	defer d.mu.Unlock()
	d.closed = true
	d.disable()
	d.running = false
	if d.history != nil {
		d.history.Close()
		d.history = nil
	}
	if d.trayReady {
		systray.Quit()
	}
	if d.smoke && d.path != "" {
		os.Remove(d.path)
		os.Remove(filepath.Dir(d.path))
	}
}
func (d *Desktop) Read(date string) (View, error) {
	d.mu.Lock()
	defer d.mu.Unlock()
	v := View{Allowed: d.allowed, Active: d.running, Status: d.status, Smoke: d.smoke}
	v.Revision = d.revision
	v.ImageApp = d.cap.app
	v.Note = d.cap.note
	v.Saved = d.cap.saved
	v.Skipped = d.cap.skipped
	v.Supported = imageApps
	if d.history == nil {
		return v, nil
	}
	day, e := time.ParseInLocation("2006-01-02", date, time.Local)
	if e != nil {
		return v, errors.New("日期无效")
	}
	v.Rows, e = d.history.Day(day)
	if f, err := os.Stat(d.path); err == nil {
		v.Bytes = f.Size()
	}
	if e != nil {
		return v, errors.New("读取时间轴失败")
	}
	return v, nil
}

var valid = regexp.MustCompile("^[a-z0-9_ .+-]{1,90}[.]exe$")

func normalize(input string) (string, error) {
	names := []string{}
	for _, s := range strings.Split(strings.ToLower(strings.ReplaceAll(input, "，", ",")), ",") {
		s = strings.TrimSpace(s)
		if s == "" {
			continue
		}
		if !valid.MatchString(s) || len(names) > 31 || strings.HasPrefix(s, "timelens") {
			return "", errors.New("请输入有效的 exe 文件名，最多 32 项")
		}
		if !permitted(strings.Join(names, ","), s) {
			names = append(names, s)
		}
	}
	return strings.Join(names, ","), nil
}
func permitted(allowed, name string) bool {
	if name == "" {
		return false
	}
	for _, s := range strings.Split(allowed, ",") {
		if s == name {
			return true
		}
	}
	return false
}
func (d *Desktop) pause(reason string) {
	d.disable()
	d.running = false
	d.status = reason
	if d.history != nil {
		d.history.Break()
	}
	if d.trayReady {
		d.revision++
		systray.SetTooltip("TimeLens · " + reason)
		systray.SetIcon(trayIcon(false))
	}
}
func (d *Desktop) Action(op, input string, id int64) error {
	d.mu.Lock()
	defer d.mu.Unlock()
	if d.history == nil {
		return errors.New("本地加密库不可用，未写入")
	}
	var e error
	switch op {
	case "save":
		s, err := normalize(input)
		if err != nil {
			return err
		}
		d.pause("已暂停")
		e = d.history.SetAllowed(s)
		if e == nil {
			d.allowed = s
		}
	case "start":
		if d.running {
			return nil
		}
		if d.allowed == "" {
			return errors.New("请先选择要记录的应用")
		}
		d.running = true
		d.status = "等待所选应用"
		if d.trayReady {
			systray.SetTooltip("TimeLens · 记录已开启")
			systray.SetIcon(trayIcon(true))
		}
	case "pause":
		d.pause("已暂停")
	case "forget":
		d.invalidate()
		d.revision++
		e = d.history.Forget(time.Now().Add(-5 * time.Minute))
	case "delete":
		d.invalidate()
		d.revision++
		e = d.history.Delete(id)
	case "remove":
		d.invalidate()
		d.revision++
		e = d.history.RemoveShot(id)
	case "clear":
		d.revision++
		d.pause("已暂停")
		e = d.history.Forget(time.Unix(0, 0))
	default:
		return errors.New("未知操作")
	}
	if e != nil {
		d.pause("写入失败，已暂停")
		return errors.New("无法更新本地数据")
	}
	return nil
}
func (d *Desktop) SmokeDone(result string) {
	if d.smoke {
		fmt.Println("UI smoke:", result)
		wr.Quit(d.ctx)
	}
}
func main() {
	d := &Desktop{smoke: len(os.Args) == 2 && os.Args[1] == "--smoke"}
	sub, _ := fs.Sub(assets, "ui")
	opt := &options.App{Title: "TimeLens · 活动时间轴", Width: 1160, Height: 820, MinWidth: 960, MinHeight: 680,
		AssetServer: &assetserver.Options{Assets: sub}, OnStartup: d.startup, OnShutdown: d.shutdown, Bind: []interface{}{d},
		OnBeforeClose: func(ctx context.Context) bool {
			d.mu.Lock()
			defer d.mu.Unlock()
			if d.running && d.trayReady {
				wr.WindowHide(ctx)
				return true
			}
			return false
		},
	}
	if !d.smoke {
		opt.SingleInstanceLock = &options.SingleInstanceLock{UniqueId: "TimeLens-M1-Activity", OnSecondInstanceLaunch: func(options.SecondInstanceData) { d.show() }}
	}
	if e := wails.Run(opt); e != nil {
		fmt.Fprintln(os.Stderr, e)
		os.Exit(1)
	}
}
