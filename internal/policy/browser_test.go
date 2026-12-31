package policy

import "testing"

func TestTransitions(t *testing.T) {
	a := Snapshot{"fixture", 1, 1, 1, true, true, true, true}
	if !Match(a, a) || Match(Snapshot{}, Snapshot{}) {
		t.Fatal("invalid baseline")
	}
	for i := 0; i < 1000; i++ {
		b := a
		switch i % 8 {
		case 0:
			b.Tab++
		case 1:
			b.Window++
		case 2:
			b.Session = "new"
		case 3:
			b.Generation++
		case 4:
			b.ConfirmedNormal = false
		case 5:
			b.Connected = false
		case 6:
			b.Focused = false
		case 7:
			b.Allowed = false
		}
		if Match(a, b) || Match(b, a) {
			t.Fatalf("accepted transition %d", i)
		}
		if i%8 >= 4 && Match(b, b) {
			t.Fatalf("invalid stable state %d", i)
		}
		a.Generation++
	}
}
