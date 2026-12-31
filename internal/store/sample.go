package store

import (
	"strings"
	"unicode"
)

type Sample struct {
	Text     string
	Image    []byte
	Packaged bool
}

// Preserve Latin tokens, adding Han bigrams within each OCR line.
func terms(text string) string {
	var words []string
	for _, line := range strings.Split(text, "\n") {
		var prev rune
		for _, c := range line {
			if unicode.IsSpace(c) {
				continue
			}
			if unicode.Is(unicode.Han, c) {
				if prev != 0 {
					words = append(words, string([]rune{prev, c}))
				}
				prev = c
			} else {
				prev = 0
			}
		}
		words = append(words, strings.FieldsFunc(line, func(c rune) bool { return !unicode.IsLetter(c) && !unicode.IsDigit(c) || unicode.Is(unicode.Han, c) })...)
	}
	return strings.Join(words, " ")
}
