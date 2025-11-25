#!/bin/bash
# Wrapper script to run pathtracer with correct shader paths

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# Run pathtracer with proper working directory
./pathtracer "$@"
