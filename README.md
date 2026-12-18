# BSD Sockets for Oberon-07

This project provides blocking IPv4/IPv6 TCP and UDP socket bindings for
Oberon-07 using OBNC and its C FFI. It consists of two Oberon modules:

- `BSDSockets`: a thin, low-level wrapper around the POSIX BSD sockets API.
  Every socket operation performs one system call (except for `EINTR` retries
  around blocking `accept`, `send`/`sendto`, and `recv`/`recvfrom`) and
  returns either a result or an error code through an output parameter.
  Address helpers use `inet_pton`, `getaddrinfo`, and `inet_ntop`. This module
  never uses `ASSERT`.
- `Sockets`: a high-level, blocking wrapper that validates arguments and
  operation results with `ASSERT`.

The first release covers IPv4, IPv6, numeric address parsing, DNS resolution
through `getaddrinfo`, TCP streams, and UDP datagrams. Unix-domain sockets,
multicast, TLS, non-blocking I/O, polling, and timeouts are not included.
`SO_REUSEADDR` is the only supported socket option.

## Public API

### BSDSockets

- `Address` and `Socket` are opaque, GC-managed pointer types created by the C
  layer. Application code must not construct or free them manually.
- `AnyFamily`, `IPv4`, `IPv6` identify address families. `AnyFamily` is
  accepted by `ResolveAddress`; socket creation requires `IPv4` or `IPv6`.
- `Stream`, `Datagram` identify socket types.
- `Read`, `Write`, `Both` identify shutdown modes.
- `NewSocket(family, socketType, VAR code): Socket`
- `Bind(socket, address, VAR code)`
- `Listen(socket, backlog, VAR code)`
- `Accept(socket, VAR address, VAR code): Socket`
- `Connect(socket, address, VAR code)`
- `Send(socket, buffer, count, offset, VAR sent, VAR code)`
- `Recv(socket, VAR buffer, VAR received, VAR code)`
- `SendTo(socket, buffer, count, offset, address, VAR sent, VAR code)`
- `RecvFrom(socket, VAR buffer, VAR address, VAR received, VAR code)`
- `Shutdown(socket, how, VAR code)`
- `Close(socket, VAR code)`
- `SetReuseAddress(socket, VAR code)`
- `LocalAddress(socket, VAR address, VAR code)`
- `SocketType(socket): INTEGER` (helper returning `Stream`, `Datagram`, or `0`)
- `ParseAddress(host, port, VAR address, VAR code)`
- `ResolveAddress(host, port, family, VAR address, VAR code)`
- `FormatAddress(address, VAR buffer, VAR code)`

All buffers are passed as `ARRAY OF CHAR` with explicit counts for sending and
the array length for receiving. This preserves binary payloads, including
embedded zero bytes.

`ParseAddress` accepts numeric IPv4 or IPv6 literals only. `ResolveAddress`
performs DNS resolution and returns the first result matching the requested
family. `FormatAddress` produces `IPv4:port` or `[IPv6]:port` using canonical
`inet_ntop` formatting. These address operations return codes (rather than
using `ASSERT`):

- `0` on success
- `EINVAL` for invalid input
- the `getaddrinfo` error code for DNS failures
- `ENOSPC` when the destination buffer is too small

### Sockets

The high-level module re-exports the address, socket, family, type, shutdown,
and error constants and provides:

- `NewSocket(family, socketType): Socket`, `NewStream(family): Socket`, and
  `NewDatagram(family): Socket`
- `Bind`, `Listen`, `Connect`, `Shutdown`, `SetReuseAddress`
- `Accept(socket, VAR address): Socket`
- `Send(socket, buffer, count)`
- `Receive(socket, VAR buffer): INTEGER`
- `SendTo(socket, buffer, count, address)`
- `ReceiveFrom(socket, VAR buffer, VAR address): INTEGER`
- `Close(socket)`
- `LocalAddress(socket, VAR address)`
- `ParseAddress`, `ResolveAddress`, `FormatAddress`

Constructors and `Accept` return `NIL` on failure. Apart from the explicit
address parsing/resolution codes, failed high-level operations terminate the
program through `ASSERT`. `Send` loops until all `count` bytes of a stream have
been accepted; for UDP it requires one complete datagram to be transferred.
`Receive` performs one receive and returns `0` for TCP EOF. `Close` is
idempotent, including `Close(NIL)`.

## Ownership and Error Model

`Socket` owns a POSIX file descriptor. The C layer allocates `Address` and
`Socket` objects through OBNC's GC allocator and registers a finalizer for
each socket that closes a forgotten descriptor during garbage collection.
Explicit `Close` is the deterministic way to release a descriptor. `Close`
marks the descriptor closed even if the underlying `close` call reports an
error, so the finalizer cannot close it a second time.

Sockets are created with `SOCK_CLOEXEC`; accepted sockets use `accept4` with
`SOCK_CLOEXEC`. Sends use `MSG_NOSIGNAL` to prevent a broken connection from
terminating the process with `SIGPIPE`. `EINTR` is retried for `accept`,
`send`/`sendto`, and `recv`/`recvfrom`; `connect` returns its error directly.
`errno` is captured immediately after each system call.

## Building

The build uses OBNC and a C compiler. `libsockets.a` contains only the
`BSDSockets` and `Sockets` object files; the OBNC runtime, `libgc`, and `libm`
remain external.

```sh
make            # build libsockets.a
make test       # build and run tests
make examples   # build examples
make clean      # remove archive, .obnc, and test/example executables
```

The default compiler command is `obnc`, and it can be overridden with
`make OBNC=/path/to/obnc`.

When linking an application against the archive, put the application's
Oberon/C object files before `libsockets.a` and link the OBNC runtime,
`libgc`, and `libm` afterwards. For example:

```sh
cc -o app app.o libsockets.a /usr/local/lib/obnc/OBNC.o -lgc -lm
```

When building with OBNC, add any standard modules used by the application
(for example `Out.o`, `Files.o`, or `ext/extArgs.o`) to the link line as well.
Test and example programs in this repository are compiled to C with
`obnc-compile` and linked explicitly against the archive so the library
boundary is exercised directly.

## Examples

- `examples/TcpEchoServer.obn`: TCP echo server on port 7000.
- `examples/TcpEchoClient.obn`: TCP client that connects to the echo server.
- `examples/UdpEcho.obn`: UDP echo server/client selected by its first
  command-line argument (`s` runs the server; anything else runs the client).

## Tests

The test suite covers:

- Numeric IPv4/IPv6 parsing, port bounds `0..65535`, formatting, DNS
  resolution for `localhost`, unknown-hostname failures, invalid-family
  filtering, and `ENOSPC` formatting.
- Two-process TCP integration on loopback with an ephemeral port: bind,
  listen, accept, connect, partial binary sends, full stream `Send`, EOF after
  `Shutdown`, idempotent `Close`, and actual local addresses. IPv4 is always
  tested; IPv6 is skipped when loopback IPv6 is unavailable.
- UDP integration: unbound sender, `ReceiveFrom` sender-address verification,
  empty datagrams, and BSD datagram truncation into a small receive buffer.
- Negative tests in separate processes verify that low-level operations report
  codes without aborting and that high-level errors trigger `ASSERT`.

The test driver is `tests/run_tests.sh`. It uses `timeout` and cleans up the
background TCP server on exit.
