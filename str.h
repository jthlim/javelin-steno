//---------------------------------------------------------------------------

#pragma once
#include <stdint.h>
#include <string.h>

//---------------------------------------------------------------------------

struct ParseCommandLineInfo {
  bool allowNegative;
  const char *errorMessage;
};

class Str {
public:
  static bool IsFingerSpellingCommand(const char *p);
  static bool IsJoinPrevious(const char *p);
  static bool ContainsKeyCode(const char *p);

  static const char *FindFirst(const char *p, int needle);
  static const char *FindLast(const char *p, int needle);
  static bool Contains(const char *p, int c) {
    return FindFirst(p, c) != nullptr;
  }

  static bool IsSpace(const char *p);

  // For a infix definition ({^xxx^}), return true for xxx being any non-word
  // character except for {^-^}
  static bool IsWordSeparator(const char *p);

  static char *Join(const char *const *p, size_t n);

  template <typename... T> static inline char *Join(T... p) {
    const char *const data[] = {p...};
    return Join(data, sizeof...(p));
  }

  // Returns an allocated string.
  static char *Asprintf(const char *p, ...);
  static size_t Sprintf(char *target, const char *p, ...);

  // Threadsafe version of strndup.
  static char *DupN(const char *p, size_t length);
  static char *DupN(const uint8_t *p, size_t length) {
    return DupN((const char *)p, length);
  }

  // Threadsafe version of strdup.
  static char *Dup(const char *p);
  static char *CreateEmpty();

  static inline bool Eq(const char *a, const char *b) {
    return strcmp(a, b) == 0;
  }
  static bool Eq(const char *a, const char *b, size_t bLength);

  // b must be lowercase.
  static bool AsciiIgnoreCaseEq(const char *a, const char *b, size_t bLength);
  static inline bool AsciiIgnoreCaseEq(const char *a, const char *b) {
    return AsciiIgnoreCaseEq(a, b, Length(b));
  }

  static inline int Compare(const char *a, const char *b) {
    return strcmp(a, b);
  }

  static inline bool ShortEq(const char *a, const char *b) {
    for (;;) {
      const int ca = *a++;
      const int cb = *b++;
      if (ca != cb) {
        return false;
      }
      if (ca == '\0') {
        return true;
      }
    }
  }

  static bool HasPrefix(const char *p, const char *prefix);
  static bool HasPrefixWord(const char *p, const char *prefix);
  static bool HasSuffix(const char *p, const char *suffix);

  // Returns the end of the write area. buffer must have enough space to store
  // the result;
  static char *WriteJson(char *buffer, const char *text);

  // Removes leading and trailing space characters.
  // Always returns a newly allocated string.
  static char *Trim(const char *data);

  template <size_t N>
  static consteval size_t ConstLength(const char (&text)[N]) {
    return N - 1;
  }
  static size_t Length(const uint8_t *p) { return strlen((const char *)p); }
  static size_t Length(const char *p) { return strlen(p); }

  // p must start with a '-' or digit, and stops parsing at the first non-digit.
  // Returns the character after the number if successful, null otherwise.
  static const char *ParseInteger(int *result, const char *p,
                                  bool allowNegative = true);

  // Parse n hex digits, returning -1 if any are invalid.
  static int ParseHexDigits(const char *p, size_t n);

  static const char *ParseCommandLine(int *results, const char *commandLine,
                                      const ParseCommandLineInfo *info,
                                      size_t count);

  // Returns nullptr if there's no word character.
  // p can be null.
  static const char *AdvanceToWordCharacter(const char *p);

  // Returns end of string if there's no following non-word character.
  // p cannot be null.
  static const char *AdvanceToNonWordCharacter(const char *p);
};

//---------------------------------------------------------------------------
