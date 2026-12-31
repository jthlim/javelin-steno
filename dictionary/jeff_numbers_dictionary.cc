//---------------------------------------------------------------------------

#include "jeff_numbers_dictionary.h"
#include "../mem.h"
#include "../str.h"
#include "../stroke.h"
#include "../writer.h"
#include <assert.h>
#include <stddef.h>

//---------------------------------------------------------------------------

StenoJeffNumbersDictionary StenoJeffNumbersDictionary::instance;

//---------------------------------------------------------------------------

// Buffer must have at least 16 bytes
// Value is max 3999.
static void ToRoman(char *outBuffer, int value, bool useLower);
static void ToWords(BufferWriter &result);

const StenoStroke ACTIVATION_MASK(StrokeMask::NUM | ~StrokeMask::ALL_STENOTYPE);
const StenoStroke ACTIVATION_MATCH(StrokeMask::NUM);

const StenoStroke ALL_DIGITS_MASK(StrokeMask::SL | StrokeMask::TL |
                                  StrokeMask::PL | StrokeMask::HL |
                                  StrokeMask::A | StrokeMask::O |
                                  StrokeMask::FR | StrokeMask::PR |
                                  StrokeMask::LR | StrokeMask::TR);

const StenoStroke CONTROL_MASK(StrokeMask::KL | StrokeMask::WL |
                               StrokeMask::RL | StrokeMask::STAR |
                               StrokeMask::E | StrokeMask::U | StrokeMask::RR |
                               StrokeMask::BR | StrokeMask::GR |
                               StrokeMask::SR | StrokeMask::DR |
                               StrokeMask::ZR);

constexpr StenoStroke DIGIT_MASKS[] = {
    StrokeMask::SL, StrokeMask::TL, StrokeMask::PL, StrokeMask::HL,
    StrokeMask::A,  StrokeMask::O,  StrokeMask::FR, StrokeMask::PR,
    StrokeMask::LR, StrokeMask::TR,
};
const char *const DIGIT_VALUES = "1234506789";

//---------------------------------------------------------------------------

static bool _EndsWith(const char *p, size_t length, const char *suffix,
                      size_t suffixLength) {
  if (length < suffixLength) {
    return false;
  }
  return Mem::Eq(p + length - suffixLength, suffix, suffixLength);
}

static void ReplaceSuffix(BufferWriter &writer, size_t offset,
                          const char *suffix) {
  assert(offset <= writer.GetCount());
  writer.Truncate(writer.GetCount() - offset);
  writer.WriteString(suffix);
}

template <size_t N>
bool EndsWith(const BufferWriter &writer, const char (&suffix)[N]) {
  return _EndsWith(writer.GetBuffer(), writer.GetCount(), suffix, N - 1);
}

//---------------------------------------------------------------------------

StenoDictionaryLookupResult
StenoJeffNumbersDictionary::Lookup(const StenoDictionaryLookup &lookup) const {
  if ((lookup.firstStroke & ACTIVATION_MASK) != ACTIVATION_MATCH) [[likely]] {
    return StenoDictionaryLookupResult::CreateInvalid();
  }

  const StenoStroke *strokes = lookup.strokes;
  const size_t length = lookup.length;

  // Do quick reject first.
  for (size_t i = 0; i < length; ++i) {
    if ((strokes[i] & ACTIVATION_MASK) != ACTIVATION_MATCH ||
        strokes[i] == ACTIVATION_MATCH) {
      return StenoDictionaryLookupResult::CreateInvalid();
    }
  }

  BufferWriter result;

  for (size_t i = 0; i < length; ++i) {
    StenoStroke control = GetDigits(result, strokes[i]);

    const StenoStroke WR = StrokeMask::WL | StrokeMask::RL;
    const StenoStroke RG = StrokeMask::RR | StrokeMask::GR;

    if (const StenoStroke KWR =
            StrokeMask::KL | StrokeMask::WL | StrokeMask::RL;
        (control & KWR) == KWR) {
      control &= ~KWR;
      if (!ProcessYear(result, 1900)) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }
    } else if (const StenoStroke RBG =
                   StrokeMask::RR | StrokeMask::BR | StrokeMask::GR;
               (control & RBG) == RBG) {
      control &= ~RBG;
      if (!ProcessYear(result, 2000)) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }
    }
    if (const StenoStroke RB = StrokeMask::RR | StrokeMask::BR;
        (control & RB) == RB) {
      // Dollars
      control &= ~RB;

      goto formatDollars;
    } else if ((control & WR) == WR) {
      // Dollars
      control &= ~WR;

    formatDollars:
      if (i + 1 != length) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }
      result.WriteString(" {*($c)}");
    } else if (const StenoStroke KR = StrokeMask::KL | StrokeMask::RL;
               (control & KR) == KR) {
      // Percent
      control &= ~KR;
      goto formatPercent;
    } else if ((control & RG) == RG) {
      // Percent
      control &= ~RG;
    formatPercent:
      if (i + 1 != length) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }
      result.WriteByte('%');
    } else if (const StenoStroke DZ = StrokeMask::DR | StrokeMask::ZR;
               (control & DZ) == DZ) {
      // Hundreds of dollars.
      control &= ~DZ;
      if (i + 1 != length) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }
      result.WriteString((control & StrokeMask::STAR).IsNotEmpty()
                             ? "000 {*($c)}"
                             : "00 {*($c)}");
    } else if (const StenoStroke BG = StrokeMask::BR | StrokeMask::GR;
               (control & StrokeMask::KL).IsNotEmpty() ||
               ((control & BG) == BG)) {
      // Time
      if (i + 1 != length) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }
      const char *minutes;
      if ((control & StrokeMask::KL).IsEmpty()) {
        minutes = ":00";
      } else if ((control & BG) == BG) {
        minutes = ":45";
      } else if ((control & StrokeMask::GR).IsNotEmpty()) {
        minutes = ":15";
      } else if ((control & StrokeMask::BR).IsNotEmpty()) {
        minutes = ":30";
      } else {
        minutes = ":00";
      }

      result.WriteString(minutes);
      if ((control & StrokeMask::SR).IsNotEmpty()) {
        result.WriteString((control & StrokeMask::STAR).IsNotEmpty() ? " p.m."
                                                                     : " a.m.");
      }

      control &=
          ~(StrokeMask::KL | StrokeMask::BR | StrokeMask::GR | StrokeMask::SR);
    } else if ((control & StrokeMask::GR).IsNotEmpty()) {
      if (i + 1 != length) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }

      ToWords(result);
      if ((control & StrokeMask::WL).IsNotEmpty()) {
        // Ordinal words
        if (EndsWith(result, "ty")) {
          // cSpell: disable-next-line
          ReplaceSuffix(result, 1, "ieth");
        } else if (EndsWith(result, "one")) {
          ReplaceSuffix(result, 3, "first");
        } else if (EndsWith(result, "two")) {
          ReplaceSuffix(result, 3, "second");
        } else if (EndsWith(result, "three")) {
          ReplaceSuffix(result, 5, "third");
        } else if (EndsWith(result, "ve")) {
          ReplaceSuffix(result, 2, "fth");
        } else if (EndsWith(result, "eight")) {
          ReplaceSuffix(result, 0, "h");
        } else if (EndsWith(result, "nine")) {
          ReplaceSuffix(result, 1, "th");
        } else {
          ReplaceSuffix(result, 0, "th");
        }
      }

      control &= ~(StrokeMask::GR | StrokeMask::WL);
    } else if ((control & (StrokeMask::WL | StrokeMask::BR)).IsNotEmpty()) {
      // Ordinals
      if (i + 1 != length) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }

      char secondLastDigit = '\0';
      char lastDigit = '\0';
      const char *p = result.GetBuffer();
      const char *end = p + result.GetCount();
      while (p < end) {
        if ('0' <= *p && *p <= '9') {
          secondLastDigit = lastDigit;
          lastDigit = *p;
        } else {
          return StenoDictionaryLookupResult::CreateInvalid();
        }
        ++p;
      }
      const char *suffix = "th";
      if (secondLastDigit != '1') {
        switch (lastDigit) {
        case '1':
          suffix = "st";
          break;
        case '2':
          suffix = "nd";
          break;
        case '3':
          suffix = "rd";
          break;
        }
      }

      result.WriteString(suffix);

      control &= ~(StrokeMask::WL | StrokeMask::BR);
    } else if ((control & (StrokeMask::RL | StrokeMask::RR)).IsNotEmpty()) {
      // Roman numerals
      if (i + 1 != length) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }

      int value = 0;
      const char *p = result.GetBuffer();
      const char *end = p + result.GetCount();
      while (p < end) {
        if ('0' <= *p && *p <= '9') {
          value = value * 10 + *p - '0';
        } else if (p + 2 == end && p[0] == '{' && p[1] == '}') {
          // This allows years to be converted to numbers
          break;
        } else {
          return StenoDictionaryLookupResult::CreateInvalid();
        }
        ++p;
        if (value > 3999) {
          break;
        }
      }
      if (value <= 0 || value > 3999) {
        return StenoDictionaryLookupResult::CreateInvalid();
      }
      char roman[16];
      ToRoman(roman, value, (control & StrokeMask::STAR) != 0);
      result.Reset();
      result.WriteString(roman);
      control &= ~(StrokeMask::RL | StrokeMask::RR);
    }

    control &= ~(StrokeMask::STAR | StrokeMask::DR | StrokeMask::ZR);
    if (control.IsNotEmpty()) {
      return StenoDictionaryLookupResult::CreateInvalid();
    }
  }

  return StenoDictionaryLookupResult::CreateDynamicString(
      result.TerminateStringAndAdoptBuffer());
}

const StenoDictionary *StenoJeffNumbersDictionary::GetDictionaryForOutline(
    const StenoGetDictionaryForOutline &lookup) const {
  for (size_t i = 0; i < lookup.length; ++i) {
    if ((lookup.strokes[i] & ACTIVATION_MASK) != ACTIVATION_MATCH) {
      return nullptr;
    }
  }
  return super::GetDictionaryForOutline(lookup);
}

const char *StenoJeffNumbersDictionary::GetName() const {
  return "jeff-numbers";
}

StenoStroke StenoJeffNumbersDictionary::GetDigits(BufferWriter &result,
                                                  StenoStroke stroke) const {
  char scratch[16];
  char *p = scratch;

  StenoStroke control = stroke & CONTROL_MASK;
  if ((stroke & ALL_DIGITS_MASK).IsNotEmpty()) {
    if ((stroke & (StrokeMask::E | StrokeMask::U)).IsEmpty()) {
      // Normal direction
      for (int i = 0; i < 10; ++i) {
        if ((stroke & DIGIT_MASKS[i]).IsNotEmpty()) {
          *p++ = DIGIT_VALUES[i];
        }
      }
    } else {
      // Reverse direction
      control &= ~(StrokeMask::E | StrokeMask::U);
      for (int i = 9; i >= 0; --i) {
        if ((stroke & DIGIT_MASKS[i]).IsNotEmpty()) {
          *p++ = DIGIT_VALUES[i];
        }
      }
    }
  }

  const StenoStroke DZ = (StrokeMask::DR | StrokeMask::ZR);
  if ((control & DZ) != DZ) {
    if ((control & StrokeMask::ZR).IsNotEmpty()) {
      if ((control & StrokeMask::STAR).IsNotEmpty()) {
        *p++ = ',';
        *p++ = '0';
        control &= ~(StrokeMask::STAR | StrokeMask::ZR);
      }
      *p++ = '0';
      *p++ = '0';
    }

    if ((control & StrokeMask::DR).IsNotEmpty() &&
        (stroke & ALL_DIGITS_MASK).IsNotEmpty()) {
      const char previousDigit = p[-1];
      *p++ = previousDigit;
      control &= ~StrokeMask::DR;
    }
  }

  if (control == (StrokeMask::STAR | StrokeMask::SR)) {
    *p++ = ',';
    control &= ~(StrokeMask::STAR | StrokeMask::SR);
  } else if ((control & StrokeMask::STAR).IsNotEmpty() &&
             ((control & (StrokeMask::RL | StrokeMask::RR | StrokeMask::SR |
                          StrokeMask::ZR))
                  .IsEmpty() ||
              control == (StrokeMask::STAR | StrokeMask::RR | StrokeMask::BR) ||
              control ==
                  (StrokeMask::WL | StrokeMask::RL | StrokeMask::STAR))) {
    *p++ = '.';
    control &= ~StrokeMask::STAR;
  }
  result.Write(scratch, p - scratch);
  return control;
}

struct RomanNumeralData {
  int value;
  const char *symbol[2];
};

constexpr RomanNumeralData ROMAN_NUMERAL_DATA[] = {
    {1000, {"M", "m"}},  {900, {"CM", "cm"}}, {500, {"D", "d"}},
    {400, {"CD", "cd"}}, {100, {"C", "c"}},   {90, {"XC", "xc"}},
    {50, {"L", "l"}},    {40, {"XL", "xl"}},  {10, {"X", "x"}},
    {9, {"IX", "ix"}},   {5, {"V", "v"}},     {4, {"IV", "iv"}},
    {1, {"I", "i"}},
};

// Not the most efficient, but it's simple.
// outBuffer must have at least 16 bytes capacity.
static void ToRoman(char *outBuffer, int value, bool useLower) {
  assert(1 <= value && value <= 3999);
  char *d = outBuffer;
  for (const RomanNumeralData &data : ROMAN_NUMERAL_DATA) {
    while (value >= data.value) {
      value -= data.value;
      const char *s = data.symbol[useLower];
      while (*s) {
        *d++ = *s++;
      }
    }
  }
  *d = '\0';
}

const char *const NUMBER_WORDS[] = {
    "zero",    "one",     "two",       "three",    "four",
    "five",    "six",     "seven",     "eight",    "nine",
    "ten",     "eleven",  "twelve",    "thirteen", "fourteen",
    "fifteen", "sixteen", "seventeen", "eighteen", "nineteen",
};

const char *const TENS[] = {
    "zero",  "ten",   "twenty",  "thirty", "forty",
    "fifty", "sixty", "seventy", "eighty", "ninety",
};

const char *const HUNDRED = " hundred";

const char *const LARGE_SUM_WORDS[] = {
    "",
    " thousand",
    " million",
    " billion",
    " trillion",
    " quadrillion",
    " quintillion",
    " sextillion",
    " septillion",
    " octillion",
    " nonillion",
    " decillion",
    // spellchecker: disable
    " undecillion",
    " duodecillion",
    " tredecillion",
    " quattuordecillion",
    " quindecillion",
    " sexdecillion",
    " septendecillion",
    " octodecillion",
    " novemdecillion",
    " vigintillion",
    // spellchecker: enable
    " ???",
};

static bool CanConvertToWords(const char *digits, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    if ('0' <= digits[i] && digits[i] <= '9') {
      continue;
    }
    if (digits[i] == ',') {
      continue;
    }
    return false;
  }
  return true;
}

static void ToWords(BufferWriter &result) {
  const char *data = result.GetBuffer();
  const size_t length = result.GetCount();
  if (!CanConvertToWords(data, length)) {
    return;
  }

  // Remove commas and leading zeros.
  SmallBufferWriter<128> digits;
  for (size_t i = 0; i < length; ++i) {
    const char c = data[i];
    if (c == ',') {
      continue;
    }
    if (c != '0' || digits.IsNotEmpty()) {
      digits.WriteByte(c);
    }
  }

  result.Reset();
  if (digits.IsEmpty()) {
    result.WriteString(NUMBER_WORDS[0]);
    return;
  }

  const char *p = digits.GetBuffer();
  const size_t digitCount = digits.GetCount();
  const size_t groupCount = (digitCount + 2) / 3;
  size_t remaining = digitCount;
  bool hasOutput = false;

  for (size_t groupIndex = groupCount; groupIndex-- > 0;) {
    const size_t groupSize = remaining - groupIndex * 3;
    remaining -= groupSize;

    int digitValues[3] = {0, 0, 0};
    for (size_t i = 3 - groupSize; i < 3; ++i) {
      digitValues[i] = *p++ - '0';
    }

    const int twoDigitValue = digitValues[1] * 10 + digitValues[2];
    if (digitValues[0] == 0 && twoDigitValue == 0) {
      // Nothing in this group of 3.
      continue;
    }

    if (hasOutput) {
      if (groupIndex > 0) {
        result.WriteString(", ");
      } else if (digitValues[0] == 0) {
        result.WriteString(" and ");
      } else {
        result.WriteByte(' ');
      }
    }
    hasOutput = true;

    if (digitValues[0] != 0) {
      result.WriteString(NUMBER_WORDS[digitValues[0]]);
      result.WriteString(HUNDRED);
      if (twoDigitValue != 0) {
        result.WriteString(" and ");
      }
    }

    if (twoDigitValue != 0) {
      if (twoDigitValue < 20) {
        result.WriteString(NUMBER_WORDS[twoDigitValue]);
      } else if (digitValues[2] == 0) {
        result.WriteString(TENS[digitValues[1]]);
      } else {
        result.WriteString(TENS[digitValues[1]]);
        result.WriteByte('-');
        result.WriteString(NUMBER_WORDS[digitValues[2]]);
      }
    }

    constexpr size_t LARGE_SUM_WORDS_COUNT =
        sizeof(LARGE_SUM_WORDS) / sizeof(*LARGE_SUM_WORDS);
    const size_t wordIndex = groupIndex < LARGE_SUM_WORDS_COUNT
                                 ? groupIndex
                                 : LARGE_SUM_WORDS_COUNT - 1;
    result.WriteString(LARGE_SUM_WORDS[wordIndex]);
  }
}

bool StenoJeffNumbersDictionary::ProcessYear(BufferWriter &result, int base) {
  int value = 0;
  const char *p = result.GetBuffer();
  const char *end = p + result.GetCount();
  while (p < end) {
    if ('0' <= *p && *p <= '9') {
      value = value * 10 + *p - '0';
    } else {
      return false;
    }
    ++p;
  }
  result.Reset();
  result.Printf("%d{}", value + base);
  return true;
}

//---------------------------------------------------------------------------
//---------------------------------------------------------------------------

#include "../unit_test.h"
#include <assert.h>
#include <stdio.h>

static void TestLookup(const char *textStroke, const char *expected) {
  StenoStroke stroke;
  stroke.Set(textStroke);
  StenoDictionaryLookupResult lookup =
      StenoJeffNumbersDictionary::instance.Lookup(&stroke, 1);
  assert(lookup.IsValid());
  const char *text = lookup.GetText();
  assert(Str::Eq(text, expected));
  lookup.Destroy();
}

static void TestLookup(const StenoStroke *strokes, size_t length,
                       const char *expected) {
  StenoDictionaryLookupResult lookup =
      StenoJeffNumbersDictionary::instance.Lookup(strokes, length);
  assert(lookup.IsValid());
  const char *text = lookup.GetText();
  assert(Str::Eq(text, expected));
  lookup.Destroy();
}

TEST_BEGIN("JeffNumbers: Test basic digits") {
  TestLookup("#S", "1");
  TestLookup("#T", "2");
  TestLookup("#P", "3");
  TestLookup("#H", "4");
  TestLookup("#A", "5");
  TestLookup("#O", "0");
  TestLookup("#-F", "6");
  TestLookup("#-P", "7");
  TestLookup("#-L", "8");
  TestLookup("#-T", "9");
}
TEST_END

TEST_BEGIN("JeffNumbers: Test multiple digits") {
  // spellchecker: disable
  TestLookup("#SD", "11");
  TestLookup("#ST", "12");
  TestLookup("#STE", "21");
  TestLookup("#STU", "21");
  TestLookup("#STEU", "21");

  TestLookup("#STP", "123");
  TestLookup("#STP-D", "1233");
  TestLookup("#STPED", "3211");

  TestLookup("#STPZ", "12300");
  TestLookup("#STP*Z", "123,000");

  TestLookup("#S*D", "11.");

  const StenoStroke strokes[] = {
      StenoStroke("#ST*"),
      StenoStroke("#PH"),
  };
  // spellchecker: enable
  TestLookup(strokes, 2, "12.34");
}
TEST_END

TEST_BEGIN("JeffNumbers: Test money") {
  // spellchecker: disable
  TestLookup("#ST-RB", "12 {*($c)}");
  TestLookup("#STWR", "12 {*($c)}");

  const StenoStroke strokes[] = {
      StenoStroke("#ST*"),
      StenoStroke("#PWHR"),
  };
  // spellchecker: enable
  TestLookup(strokes, 2, "12.34 {*($c)}");
}
TEST_END

TEST_BEGIN("JeffNumbers: Test percents") {
  // spellchecker: disable
  TestLookup("#ST-RG", "12%");
  TestLookup("#STKR", "12%");

  const StenoStroke strokes[] = {
      StenoStroke("#ST*"),
      StenoStroke("#KPHR"),
  };
  // spellchecker: enable
  TestLookup(strokes, 2, "12.34%");
}
TEST_END

TEST_BEGIN("JeffNumbers: Test time") {
  // spellchecker: disable
  TestLookup("#SK", "1:00");
  TestLookup("#S-BG", "1:00");
  TestLookup("#SK-G", "1:15");
  TestLookup("#SK-B", "1:30");
  TestLookup("#SK-BG", "1:45");

  TestLookup("#SK-BGS", "1:45 a.m.");
  TestLookup("#SK*BGS", "1:45 p.m.");
  // spellchecker: enable
}
TEST_END

TEST_BEGIN("JeffNumbers: Test ordinals") {
  // spellchecker: disable
  TestLookup("#SW", "1st");
  TestLookup("#S-B", "1st");
  TestLookup("#SW-D", "11th");
  TestLookup("#STWE", "21st");

  TestLookup("#TW", "2nd");
  TestLookup("#T-B", "2nd");
  TestLookup("#STW", "12th");
  TestLookup("#TW-D", "22nd");

  TestLookup("#PW", "3rd");
  TestLookup("#P-B", "3rd");
  TestLookup("#SPW", "13th");
  TestLookup("#TPW", "23rd");

  TestLookup("#WH", "4th");
  TestLookup("#H-B", "4th");
  TestLookup("#SWH", "14th");
  TestLookup("#TWH", "24th");
  // spellchecker: enable
}
TEST_END

TEST_BEGIN("JeffNumbers: Test roman numerals") {
  // spellchecker: disable
  char buffer[16];
  ToRoman(buffer, 1, false);
  assert(Str::Eq(buffer, "I"));

  ToRoman(buffer, 3, false);
  assert(Str::Eq(buffer, "III"));

  ToRoman(buffer, 4, false);
  assert(Str::Eq(buffer, "IV"));

  ToRoman(buffer, 47, false);
  assert(Str::Eq(buffer, "XLVII"));

  ToRoman(buffer, 1977, false);
  assert(Str::Eq(buffer, "MCMLXXVII"));

  ToRoman(buffer, 3888, false);
  assert(Str::Eq(buffer, "MMMDCCCLXXXVIII"));

  TestLookup("#STR", "XII");
  TestLookup("#ST-R", "XII");

  const StenoStroke strokes[] = {
      StenoStroke("#S-T"),
      StenoStroke("#AEURT"),
  };
  TestLookup(strokes, 2, "MCMXCV");

  const StenoStroke romanYears[] = {
      StenoStroke("#HR-RBGT"),
  };
  TestLookup(romanYears, 1, "MMXLIX");

  // spellchecker: enable
}
TEST_END

static void TestWord(const char *input, const char *expectedOutput) {
  BufferWriter writer;
  writer.WriteString(input);
  ToWords(writer);
  char *result = writer.TerminateStringAndAdoptBuffer();

  if (!Str::Eq(result, expectedOutput)) {
    printf("'%s' gave '%s', expected '%s'\n", input, result, expectedOutput);
    assert(Str::Eq(result, expectedOutput));
  }

  free(result);
}

TEST_BEGIN("JeffNumbers: Test words") {
  TestWord("0", "zero");
  TestWord("1", "one");
  TestWord("2", "two");
  TestWord("3", "three");
  TestWord("4", "four");
  TestWord("5", "five");
  TestWord("6", "six");
  TestWord("7", "seven");
  TestWord("8", "eight");
  TestWord("9", "nine");
  TestWord("10", "ten");
  TestWord("11", "eleven");
  TestWord("12", "twelve");
  TestWord("13", "thirteen");
  TestWord("14", "fourteen");
  TestWord("15", "fifteen");
  TestWord("16", "sixteen");
  TestWord("17", "seventeen");
  TestWord("18", "eighteen");
  TestWord("19", "nineteen");
  TestWord("20", "twenty");
  TestWord("21", "twenty-one");
  TestWord("22", "twenty-two");
  TestWord("23", "twenty-three");
  TestWord("100", "one hundred");
  TestWord("101", "one hundred and one");
  TestWord("147", "one hundred and forty-seven");
  TestWord("1000", "one thousand");
  TestWord("1001", "one thousand and one");
  TestWord("1100", "one thousand one hundred");
  TestWord("123100", "one hundred and twenty-three thousand one hundred");
  TestWord("1000000", "one million");
  TestWord("1,000,000", "one million");
  TestWord("1,000,070", "one million and seventy");
  TestWord("1,001,070", "one million, one thousand and seventy");
  TestWord("1,023,040", "one million, twenty-three thousand and forty");
}
TEST_END

TEST_BEGIN("JeffNumbers: Test ordinal words") {
  // spellchecker: disable
  TestLookup("#STG", "twelve");

  TestLookup("#WOG", "zeroth");
  TestLookup("#SWG", "first");
  TestLookup("#TWG", "second");
  TestLookup("#PWG", "third");
  TestLookup("#WHG", "fourth");
  TestLookup("#WAG", "fifth");
  TestLookup("#W-FG", "sixth");
  TestLookup("#W-PG", "seventh");
  TestLookup("#W-LG", "eighth");
  TestLookup("#W-GT", "ninth");
  TestLookup("#SWOG", "tenth");
  TestLookup("#SWGD", "eleventh");
  TestLookup("#STWG", "twelfth");
  TestLookup("#SPWG", "thirteenth");

  TestLookup("#TWOG", "twentieth");
  // spellchecker: enable
}
TEST_END

TEST_BEGIN("JeffNumbers: #E, #EU, #U are not valid") {
  const StenoStroke testStrokes[] = {
      StenoStroke("#E"),
      StenoStroke("#U"),
      StenoStroke("#EU"),
  };

  for (const StenoStroke stroke : testStrokes) {
    assert(StenoJeffNumbersDictionary::instance.Lookup(&stroke, 1).IsValid() ==
           false);
  }
}
TEST_END

//---------------------------------------------------------------------------
