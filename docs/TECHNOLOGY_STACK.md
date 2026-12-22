# Boots Technology Stack Decision

**Status:** Initial direction; revisit when target hardware and deployment constraints are known.

## Selection principles

Choose languages and frameworks from Boots' requirements, not from familiarity or the technology used by unrelated projects. The deciding factors are target hardware and operating systems, real-time constraints, memory and power budgets, security boundaries, available toolchains, long-term maintenance, and verification requirements.

The word "military" does not itself determine a programming language. Procurement, platform, assurance, and interoperability requirements will matter more than a language label.

## Proposed language roles

| Technology | Current decision | Appropriate role |
|---|---|---|
| C++17 (or newer after toolchain review) | Primary native implementation | Portable core, bounded signal processing, device interfaces, local state machines, safety supervisor and platform-independent domain logic |
| Python 3 | Research and test tooling | Offline datasets, simulation, model experiments, test generation, evaluation and analysis; not a hard real-time protection loop |
| Dart / Flutter | Not selected | Consider only if a cross-platform human-facing configuration, maintenance or diagnostics interface is justified |
| Kotlin | Not selected | Consider only for Android-specific platform integration that cannot be cleanly handled by the chosen native or cross-platform layer |
| Rust | Candidate for a focused evaluation | Potentially useful for isolated services or parsers where memory safety is valuable; do not introduce until a concrete module and deployment toolchain justify it |

CMake remains the native build system. CI configuration is workflow tooling, not a product runtime language. Data contracts should begin with small, versioned, language-neutral schemas; select a serialization format only when a real transport or storage requirement exists.

## Why Dart and Kotlin are not defaults

- Dart is a UI choice, not a military systems requirement. Boots does not need Flutter merely because other applications use it.
- Kotlin is primarily relevant if Android is a selected deployment platform and its native APIs or services are required.
- If Boots targets embedded Linux, a dedicated wearable platform, or multiple hardware classes, neither language may be needed in the core product.
- A user interface should remain outside time-critical protection paths. Loss or restart of the interface must not disable local protective behavior.

## Proposed architecture boundary

Keep platform-specific code behind small adapters. The portable Boots core should not depend on Flutter widgets, Android application classes, or a particular vendor SDK. Device adapters should translate hardware events into validated, timestamped observations; they should not bypass safety policy.

## Decision gates before adding a language

Add a language only when a concrete requirement demonstrates that it offers a material advantage in one or more of:

- supported target hardware and operating-system APIs;
- predictable performance and resource use;
- memory and concurrency safety;
- available verification, static analysis, and test tooling;
- security maintenance and supply-chain support;
- maintainability by the team that will own the deployed system.

Do not split one tightly coupled real-time path across multiple language runtimes without a measured reason and a well-defined interface.

## Open platform questions

These remain undecided and should be resolved before committing to a UI or platform framework:

- Which processors and operating systems are actually targeted?
- Is the first deliverable a wearable device, a phone-connected prototype, or a host-based demonstrator?
- What are the measured CPU, memory, battery, boot-time, and thermal budgets?
- Which sensor and audio interfaces are available on the chosen hardware?
- What assurance, update, logging, and maintenance constraints apply?

Until these are answered, C++ plus Python is the smallest defensible starting stack; Dart, Kotlin, and Rust remain conditional choices.
