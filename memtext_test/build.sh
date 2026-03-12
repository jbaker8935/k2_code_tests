#!/bin/bash
# Build wrapper for MP3 Overrun
# Run the actual build
echo "Running full build..."
../../llvm-mos/f256dev/f256build.sh ../memtext_test "$@"
