package policy

// Snapshot contains no URL, title or content. Generation increments on every
// navigation, focus change, disconnect and policy revision, including A→B→A.
type Snapshot struct {
	Session                                      string
	Tab, Window, Generation                      uint64
	ConfirmedNormal, Connected, Focused, Allowed bool
}

func (s Snapshot) valid() bool {
	return s.Session != "" && s.Tab > 0 && s.Window > 0 && s.Generation > 0 && s.ConfirmedNormal && s.Connected && s.Focused && s.Allowed
}
func Match(before, after Snapshot) bool { return before.valid() && before == after }
