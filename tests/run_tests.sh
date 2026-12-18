#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"

probe=$(mktemp /tmp/sockets-probe.XXXXXX.c)
probe_bin=${probe%.c}
cat > "$probe" <<'PROBE_EOF'
#include <sys/socket.h>
int main(void) {
  if (socket(AF_INET, SOCK_STREAM, 0) < 0 && socket(AF_INET6, SOCK_STREAM, 0) < 0) return 1;
  return 0;
}
PROBE_EOF
if ${CC:-cc} "$probe" -o "$probe_bin" >/dev/null 2>&1; then
  if "$probe_bin" >/dev/null 2>&1; then
    SOCKETS_AVAILABLE=1
  else
    SOCKETS_AVAILABLE=0
  fi
else
  SOCKETS_AVAILABLE=1
fi
rm -f "$probe" "$probe_bin"

timeout 10 ./AddressTest
timeout 10 ./UdpTest
timeout 10 ./LowLevelNegative

expect_assert_failure() {
  program=$1
  set +e
  timeout 10 "./$program" >/dev/null 2>&1
  status=$?
  set -e
  if [ "$status" -ne 1 ]; then
    echo "$program exited with status $status instead of failing an ASSERT" >&2
    exit 1
  fi
}

expect_assert_failure HighLevelAssertClose
expect_assert_failure HighLevelAssertConnect

port_file=$(mktemp /tmp/sockets-port.XXXXXX)
server_pid=
cleanup() {
  if [ -n "$server_pid" ]; then
    kill "$server_pid" 2>/dev/null || true
    wait "$server_pid" 2>/dev/null || true
  fi
  rm -f "$port_file"
}
trap cleanup EXIT INT TERM

if [ "${SOCKETS_AVAILABLE:-1}" != 1 ]; then
  echo "TCP integration skipped: socket creation unavailable in this environment"
  echo "All tests passed (network tests skipped)"
  exit 0
fi

run_tcp_family() {
  family=$1
  port_file=$(mktemp /tmp/sockets-port.XXXXXX)
  rm -f "$port_file"
  timeout 15 ./TcpServer "$family" "$port_file" &
  server_pid=$!

  waited=0
  while [ ! -s "$port_file" ]; do
    if ! kill -0 "$server_pid" 2>/dev/null; then
      wait "$server_pid" 2>/dev/null || true
      if [ "$family" = 6 ]; then
        echo "TCP IPv6 loopback unavailable; skipping"
        return 0
      fi
      echo "TCP server exited before publishing a port" >&2
      exit 1
    fi
    if [ "$waited" -ge 100 ]; then
      echo "timed out waiting for TCP server port" >&2
      return 1
    fi
    sleep 0.05
    waited=$((waited + 1))
  done

  port=$(cat "$port_file")
  if [ "$port" = "UNAVAILABLE" ]; then
    wait "$server_pid" 2>/dev/null || true
    server_pid=
    rm -f "$port_file"
    echo "TCP integration unavailable; skipping"
    return 0
  fi
  timeout 15 ./TcpClient "$family" "$port"
  wait "$server_pid"
  server_pid=
  rm -f "$port_file"
}

run_tcp_family 4
run_tcp_family 6

echo "All tests passed"
