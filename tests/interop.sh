#!/usr/bin/env bash
# DNP3 against another implementation : opendnp3 (Apache 2.0), written
# independently of this package. Built here from source by the test ; never
# linked into the package.
#
# Usage : ./tests/interop.sh [amc-binary]       (Linux, macOS)
# Env   : OPENDNP3, an opendnp3 source tree already built with cmake in
#         $OPENDNP3/build (default ~/ext/opendnp3) ; without it : SKIP.
#
# Checks :
#   1. the package's master against an opendnp3 outstation : integrity
#      (every static variation, a multi-fragment response), restart bit
#      cleared, clock set, controls (latch, trip / close, analog outputs in
#      four types, direct and select-before-operate) done, refused (LOCAL)
#      and not supported, events of every kind (absolute time, relative
#      time after a CTO), unsolicited reporting, link status answered
#   2. an opendnp3 master against the package's outstation simulator :
#      integrity, restart bit, LAN time synchronization, events with time,
#      controls done and refused

set -uo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
AMC="${1:-$(command -v amc)}"
OPENDNP3="${OPENDNP3:-$HOME/ext/opendnp3}"
LIB="$OPENDNP3/build/cpp/lib"
if [ ! -f "$LIB/libopendnp3.so" ]; then echo "SKIP : no opendnp3 build in $OPENDNP3/build"; exit 0; fi

DEV_TAG="v0.0.0-dev"; DEV_REV="localdev"
DEV_DIR="$HOME/.amalgame/packages/github.com/amalgame-lang/amalgame-dnp3/${DEV_TAG}_${DEV_REV}"
rm -rf "$DEV_DIR" /tmp/amc-pkg-Dnp3*
mkdir -p "$DEV_DIR"
cp "$ROOT/facade.am" "$ROOT/amalgame.toml" "$DEV_DIR/"
cp -r "$ROOT/runtime" "$DEV_DIR/runtime"
WORK="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null; rm -rf "$WORK" "$DEV_DIR"' EXIT
cd "$WORK"
printf '\n[dependencies.dnp3]\ngit = "github.com/amalgame-lang/amalgame-dnp3"\ntag = "%s"\n' "$DEV_TAG" > amalgame.toml
printf '\n[[package]]\nname = "dnp3"\ngit  = "github.com/amalgame-lang/amalgame-dnp3"\ntag  = "%s"\nrev  = "%s"\n' "$DEV_TAG" "$DEV_REV" > amalgame.lock
cp "$ROOT/tests/interop/dn_tool.am" .
if ! "$AMC" build dn_tool.am -o dn_tool > build.log 2>&1; then grep -iE "error|undefined" build.log | head; echo "FAIL build (dn_tool)"; exit 1; fi
if ! g++ -std=c++14 -O1 -I"$OPENDNP3/cpp/lib/include" "$ROOT/tests/interop/peer.cpp" -L"$LIB" -lopendnp3 -pthread -o peer > peer.build.log 2>&1; then head -20 peer.build.log; echo "FAIL build (peer)"; exit 1; fi
export LD_LIBRARY_PATH="$LIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

PASS=0; FAIL=0
count() { PASS=$((PASS + $(grep -c '^\[PASS\]' "$1"))); FAIL=$((FAIL + $(grep -c '^\[FAIL\]' "$1"))); grep -E '^\[(PASS|FAIL)\]' "$1" | sed 's/^/  /'; }

echo "── the package's master, an opendnp3 outstation"
PORT=12520
./peer outstation $PORT > peer.log 2>&1 & P=$!
for i in $(seq 50); do grep -q ready peer.log && break; sleep 0.1; done
timeout 90 ./dn_tool client $PORT > out.log 2>&1
kill $P 2>/dev/null; wait $P 2>/dev/null
count out.log
# opendnp3 printed each control it executed : the package's are there.
for want in "crob 0 on direct" "ao 0 float 245.5" "ao 0 int32 1000" "ao 0 int16 -300" "ao 0 double 0.125" "crob 1 on sbo" "crob 1 off direct"; do
    if grep -q "$want" peer.log; then echo "  [PASS] opendnp3 executed : $want"; PASS=$((PASS + 1)); else echo "  [FAIL] opendnp3 did not execute : $want"; FAIL=$((FAIL + 1)); fi
done
opens=$(grep -c "channel state change: OPEN$" peer.log)
if [ "$opens" = "1" ]; then echo "  [PASS] one connection all along : opendnp3's link status requests answered"; PASS=$((PASS + 1)); else echo "  [FAIL] opendnp3 opened the link $opens times"; FAIL=$((FAIL + 1)); fi
if grep -qE "^crob (5|9)|^ao 1 " peer.log; then echo "  [FAIL] a refused control was executed"; FAIL=$((FAIL + 1)); else echo "  [PASS] refused controls not executed"; PASS=$((PASS + 1)); fi

echo "── an opendnp3 master, the package's outstation simulator"
PORT=12522
./dn_tool server $PORT > out.log 2>&1 & T=$!
for i in $(seq 50); do grep -q ready out.log && break; sleep 0.1; done
timeout 60 ./peer master $PORT > peer.log 2>&1
wait $T
count peer.log
count out.log

echo ""
echo "PASS: $PASS | FAIL: $FAIL"
[ $FAIL -eq 0 ] && [ $PASS -gt 0 ]
