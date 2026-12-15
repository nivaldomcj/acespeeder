# Good and Bad Tests

## Good Tests

**Integration-style**: Test through real interfaces, not mocks of internal parts.

```cpp
// GOOD: Tests observable behavior
TEST_CASE("a stalled frame runs at most the tick cap") {
  FixedTimestep timestep{10ms, 5};
  REQUIRE(timestep.Advance(2s) == 5);
  REQUIRE(timestep.Advance(0ms) == 0);
}
```

Characteristics:

- Tests behavior users/callers care about
- Uses public API only
- Survives internal refactors
- Describes WHAT, not HOW
- One logical assertion per test

## Bad Tests

**Implementation-detail tests**: Coupled to internal structure.

```cpp
// BAD: Tests implementation details
TEST_CASE("Advance stores the remainder in pending") {
  FixedTimestep timestep{10ms, 5};
  timestep.Advance(25ms);
  REQUIRE(FixedTimestepTestAccess::Pending(timestep) == 5ms);
}
```

Red flags:

- Mocking internal collaborators
- Testing private members (friend test classes, `#define private public`)
- Asserting on call counts/order
- Test breaks when refactoring without behavior change
- Test name describes HOW not WHAT
- Verifying through external means instead of interface

```cpp
// BAD: Bypasses interface to verify
TEST_CASE("Save writes the best lap at byte 12") {
  SaveFile::Write(path, SaveData{.bestLap = 61'250ms});
  REQUIRE(ReadBytes(path)[12] == 0x42);
}

// GOOD: Verifies through interface
TEST_CASE("a saved best lap loads back") {
  SaveFile::Write(path, SaveData{.bestLap = 61'250ms});
  REQUIRE(SaveFile::Read(path).bestLap == 61'250ms);
}
```

When the byte layout itself is the contract (a format the original game reads), test it against a file from the player's copy of the original, read at test time and skipped when absent (never a copy committed as a fixture), not against offsets copied from our own code.

**Tautological tests**: Expected value restates the implementation, so the test passes by construction.

```cpp
// BAD: Expected value is recomputed the way the code computes it
TEST_CASE("lap time sums the sector times") {
  const std::array sectors{20ms, 30ms};
  const auto expected = sectors[0] + sectors[1];
  REQUIRE(LapTime(sectors) == expected);
}

// GOOD: Expected value is an independent, known literal
TEST_CASE("lap time sums the sector times") {
  REQUIRE(LapTime(std::array{20ms, 30ms}) == 50ms);
}
```
