# FM24 Trainer

## Code Style

- Use `const` where possible.
- Functions must use a verb-noun naming style where possible, e.g. `getUser`,
  `hasEmailAddress`, `setDogAge`. They may be prefixed with an entity or domain,
  reflecting how they would appear in an OOP project, e.g. `test->assertIntEq`
  becomes `test_assertIntEq`.
- Unless something is intended to be read by a person, it does not need to be
  a string.

### Organisation

- Constants defined by the `#define` keyword should be in header files, grouped
  by domain, in **./src/defines/**.
- Enums should be in header files, grouped by domain, in **./src/enums/**.
- Structs or types defined by the `typedef` keyword should be header files,
  grouped by domain, in **./src/types/**.
- Tests should be defined in **./tests/**. Constants, enums, structs and types
  used only by tests are exempt from the rules above and may be defined there.
- Source code should be grouped in to logical files by domain or feature.
- Separate concerns.
- Reuse code after using the same behaviour for the third time; relocate common
  code if necessary in order to make it available to multiple source files.

## Testing

- Tests should provide enough coverage to prove that visuals and behaviours
  have not regressed between commits.
- Tests should be written to prove that new work does what it set out to and
  tests must be run to verify that the work is on-track.

## Version control

- Never commit or push without asking
- Do not attribute authorship of commits to anyone
- Commit messages must consist of up to 110 characters in the subject
  and nothing else.
