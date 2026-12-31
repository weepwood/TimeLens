package main

import (
	"bytes"
	"encoding/binary"
	"encoding/json"
	"testing"
	"timelens/internal/policy"
)

func TestFraming(t *testing.T) {
	var in, out bytes.Buffer
	a := policy.Snapshot{Session: "fixture", Tab: 1, Window: 2, Generation: 1, ConfirmedNormal: true, Connected: true, Focused: true, Allowed: true}
	for _, ok := range []bool{true, false} {
		b := a
		b.Connected = ok
		buf, _ := json.Marshal(map[string]policy.Snapshot{"before": a, "after": b})
		binary.Write(&in, binary.LittleEndian, uint32(len(buf)))
		in.Write(buf)
		if err := serve(&in, &out); err != nil {
			t.Fatal(err)
		}
		var n uint32
		if binary.Read(&out, binary.LittleEndian, &n) != nil || int(n) != out.Len() {
			t.Fatal("length")
		}
		want, _ := json.Marshal(map[string]bool{"match": ok})
		if !bytes.Equal(out.Bytes(), want) {
			t.Fatal("response")
		}
		out.Reset()
	}
	for _, n := range []uint32{0, 1, 4097} {
		binary.Write(&in, binary.LittleEndian, n)
		if serve(&in, &out) == nil {
			t.Fatal("bad frame")
		}
	}
}
