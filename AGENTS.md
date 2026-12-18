# Oberon-07 Bindings for the BSD Sockets API

- **Compiler:** OBNC (Oberon-07), using its FFI to interface with C libraries.
- **Build system:** plain `make`.
- **Target platform:** Linux.

## Scope

- Start with basic TCP and UDP sockets.
- Provide both low-level BSD Sockets bindings and higher-level Oberon wrappers.
- Report API errors with `ASSERT`.
- Support `make` targets for building Oberon modules and the C library, plus tests and examples.

## Guidelines

- Keep low-level bindings small and close to the BSD Sockets API.
- Keep higher-level wrappers focused on common socket operations and avoid unnecessary abstraction.
- Keep changes consistent with existing Oberon and C conventions.
- Verify changes with the relevant `make` targets.
