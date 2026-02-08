#!/bin/bash
#
# Run sysward test suite
#

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/build/tests"

echo "Building tests..."
mkdir -p "$BUILD_DIR"

# Compile tests
gcc -Wall -Wextra -std=c11 -o "$BUILD_DIR/test_metrics" "$SCRIPT_DIR/test_metrics.c"
gcc -Wall -Wextra -std=c11 -o "$BUILD_DIR/test_json" "$SCRIPT_DIR/test_json.c"

echo ""
echo "Running tests..."
echo ""

FAILED=0

"$BUILD_DIR/test_metrics" || FAILED=1
echo ""
"$BUILD_DIR/test_json" || FAILED=1

echo ""
if [ $FAILED -eq 0 ]; then
    echo "All tests passed!"
    exit 0
else
    echo "Some tests failed!"
    exit 1
fi
