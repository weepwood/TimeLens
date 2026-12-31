//go:build windows && cgo

package main

import (
	"context"
	"errors"
	"time"
)

// Native smoke mode uses a disposable DB and the bundled synthetic window.
// This method cannot be used by a regular desktop session.
func (d *Desktop) SmokeFrame() error {
	if !d.smoke {
		return errors.New("仅限自动测试")
	}
	ctx, cancel := context.WithTimeout(d.ctx, 15*time.Second)
	defer cancel()
	for i := 1; i <= 2; i++ {
		s, e := capture(ctx, request{Target: Target{PID: uint32(i)}}, true)
		if e != nil {
			return e
		}
		k, e := fingerprint(s)
		if e != nil {
			return e
		}
		d.mu.Lock()
		if d.history == nil || !d.running {
			d.mu.Unlock()
			return errors.New("missing session")
		}
		d.cap.app = "sample.exe"
		t := ticket{epoch: d.cap.epoch, span: d.history.Current(), at: time.Now()}
		d.commit(t, s, k)
		d.commit(t, s, k)
		passed := d.cap.saved == i && d.cap.skipped == i
		d.mu.Unlock()
		if !passed {
			return errors.New("dedup")
		}
	}
	return nil
}
