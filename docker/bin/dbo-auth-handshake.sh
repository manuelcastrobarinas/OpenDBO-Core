#!/usr/bin/env bash
# Healthy when Auth answers the real client greeting: a 50-byte SYS_SECURE_KEY.
#
#   dbo-auth-handshake [port]
#
# Packet layout (NtlPacket.h STHeaderBase 16 B + sSYS_SECURE_KEY 34 B = 50 B on the wire):
#   bytes 0-1   wPacketLen is the BODY length (low 15 bits) and must be 34
#   bytes 16-17 opcode WORD little-endian, SYS_SECURE_KEY = 18
#   bytes 18-49 X25519 public key (32 B)
# Live Auth 2026-12-30 15:35 sent 50 B with body_len 34 and opcode 18.
#
# A TCP connect alone is not enough: after the accept-pool leak the port stayed
# in LISTEN and never sent this greeting. This probe consumes one AcceptEx slot;
# Auth replenishes the pool when the probe closes, provided the counters are not leaked.
set -u
port="${1:-20200}"
host="${DBO_AUTH_HANDSHAKE_HOST:-127.0.0.1}"
timeout_s="${DBO_AUTH_HANDSHAKE_TIMEOUT:-2}"

if ! command -v timeout >/dev/null 2>&1; then
  echo "timeout command missing" >&2
  exit 2
fi

# Read exactly 50 bytes from the Auth port. timeout kills a hung handshake.
payload="$(timeout "$timeout_s" bash -c '
  exec 3<>"/dev/tcp/'"$host"'/'"$port"'" || exit 1
  dd bs=50 count=1 <&3 2>/dev/null | od -An -tx1 -N50
  exec 3<&-
  exec 3>&-
')" || {
  echo "auth handshake: no SYS_SECURE_KEY from ${host}:${port} in ${timeout_s}s" >&2
  exit 1
}

# Normalise od output to 50 hex bytes.
bytes="$(echo "$payload" | tr -s ' \n' ' ' | sed 's/^ //;s/ $//')"
count="$(echo "$bytes" | wc -w | tr -d ' ')"
if [ "$count" -ne 50 ]; then
  echo "auth handshake: got ${count} bytes, expected 50" >&2
  exit 1
fi

# Packet length is the low 15 bits of the first WORD (little endian).
b0="$(echo "$bytes" | awk '{print $1}')"
b1="$(echo "$bytes" | awk '{print $2}')"
len=$(( 16#$b0 + (16#$b1 & 0x7f) * 256 ))
if [ "$len" -ne 34 ]; then
  echo "auth handshake: body length ${len}, expected 34 (50 B on the wire)" >&2
  exit 1
fi

op0="$(echo "$bytes" | awk '{print $17}')"
op1="$(echo "$bytes" | awk '{print $18}')"
opcode=$(( 16#$op0 + 16#$op1 * 256 ))
if [ "$opcode" -ne 18 ]; then
  echo "auth handshake: opcode ${opcode}, expected SYS_SECURE_KEY 18" >&2
  exit 1
fi

exit 0
