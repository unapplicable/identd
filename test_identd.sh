#!/bin/bash
# Identd Integration Test Suite

set -e

SERVER="127.0.0.1"
PORT="113"
LOGFILE="test_identd.log"

GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
NC='\033[0m'

TESTS_RUN=0
TESTS_PASSED=0
TESTS_FAILED=0

log() {
    echo "[$(date +'%Y-%m-%d %H:%M:%S')] $*" | tee -a "$LOGFILE"
}

pass() {
    echo -e "${GREEN}[PASS]${NC} $1"
    log "PASS: $1"
    TESTS_PASSED=$((TESTS_PASSED + 1))
    TESTS_RUN=$((TESTS_RUN + 1))
}

fail() {
    echo -e "${RED}[FAIL]${NC} $1"
    log "FAIL: $1"
    TESTS_FAILED=$((TESTS_FAILED + 1))
    TESTS_RUN=$((TESTS_RUN + 1))
}

cleanup() {
    log "Cleaning up..."
    if [ -n "$IDENTD_PID" ]; then
        kill "$IDENTD_PID" 2>/dev/null || true
        wait "$IDENTD_PID" 2>/dev/null || true
    fi
}

trap cleanup EXIT

echo "Identd Test Suite - $(date)" > "$LOGFILE"
log "Testing identd on $SERVER:$PORT"

cd /home/lauri/dev/identd

log "Building identd..."
make clean > /dev/null 2>&1
make > /dev/null 2>&1
log "Build complete"

log "Starting identd..."
./bin/identd testuser 127.0.0.1 &
IDENTD_PID=$!
sleep 0.5

if ! kill -0 "$IDENTD_PID" 2>/dev/null; then
    fail "identd failed to start"
    exit 1
fi
pass "identd started successfully"

log "Test 1: Valid request"
RESPONSE=$(echo -ne "113,12345\r\n" | nc -w1 $SERVER $PORT | tr -d '\r\n')
if [ "$RESPONSE" = "113,12345:USERID:UNIX:testuser" ]; then
    pass "Valid request returns correct response"
else
    fail "Expected '113,12345:USERID:UNIX:testuser', got '$RESPONSE'"
fi

log "Test 2: Invalid request (no comma)"
RESPONSE=$(echo -ne "11312345\r\n" | nc -w1 $SERVER $PORT | tr -d '\r\n')
if [ "$RESPONSE" = "INVALID" ]; then
    pass "Invalid request returns INVALID"
else
    fail "Expected 'INVALID', got '$RESPONSE'"
fi

log "Test 3: Invalid port"
RESPONSE=$(echo -ne "0,12345\r\n" | nc -w1 $SERVER $PORT | tr -d '\r\n')
if [ "$RESPONSE" = "INVALID" ]; then
    pass "Invalid port returns INVALID"
else
    fail "Expected 'INVALID', got '$RESPONSE'"
fi

log "Test 4: Multiple requests in sequence"
for i in 1 2 3; do
    RESPONSE=$(echo -ne "80,443\r\n" | nc -w1 $SERVER $PORT | tr -d '\r\n')
    if [ "$RESPONSE" != "80,443:USERID:UNIX:testuser" ]; then
        fail "Request $i failed"
        break
    fi
done
if [ $i -eq 3 ]; then
    pass "Multiple requests handled correctly"
fi

log "Test 5: Empty request"
RESPONSE=$(echo -ne "\r\n" | nc -w1 $SERVER $PORT | tr -d '\r\n')
if [ "$RESPONSE" = "INVALID" ]; then
    pass "Empty request returns INVALID"
else
    fail "Expected 'INVALID', got '$RESPONSE'"
fi

log "Test 6: Non-numeric ports"
RESPONSE=$(echo -ne "abc,123\r\n" | nc -w1 $SERVER $PORT | tr -d '\r\n')
if [ "$RESPONSE" = "INVALID" ]; then
    pass "Non-numeric ports return INVALID"
else
    fail "Expected 'INVALID', got '$RESPONSE'"
fi

echo ""
log "=== Results ==="
echo "Tests run: $TESTS_RUN"
echo "Tests passed: $TESTS_PASSED"
echo "Tests failed: $TESTS_FAILED"

if [ $TESTS_FAILED -gt 0 ]; then
    echo -e "${RED}SOME TESTS FAILED${NC}"
    exit 1
else
    echo -e "${GREEN}ALL TESTS PASSED${NC}"
    exit 0
fi
