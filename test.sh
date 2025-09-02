#!/usr/bin/env bash
set -euo pipefail

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

print_status(){ echo -e "${GREEN}[TEST]${NC} $1"; }
print_error(){ echo -e "${RED}[ERROR]${NC} $1"; }
print_warning(){ echo -e "${YELLOW}[WARN]${NC} $1"; }

print_status "Building project via build.sh"
./build.sh

print_warning "Skeleton tests are placeholders. Implement real tests here."
print_status "OK (placeholder)"
