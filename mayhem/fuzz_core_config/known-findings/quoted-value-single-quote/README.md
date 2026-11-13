# ConfigInit: a value that is a single `"` underflows the string index

- Reproduce: `/mayhem/fuzz_core_config-standalone mayhem/fuzz_core_config/known-findings/quoted-value-single-quote/single-quote.cfg`
  (UBSan: `config.c:558:21: addition of unsigned offset ... overflowed`)
- Cause: `ConfigInit` (`src/api/config.c:555-558`) treats a value as a quoted string when its first and last
  characters are `"`. For the one-character value `"` both checks hit the same byte; after `l.value++` the
  string is empty and `l.value[strlen(l.value)-1] = 0` indexes with `(size_t)-1`.
- Impact: pointer-arithmetic overflow (UB). In practice the write lands on the opening quote, one byte before
  `l.value`, inside the buffer; the parameter is then stored as an empty string.
- Fix: require `strlen(l.value) >= 2` before stripping the quotes.
