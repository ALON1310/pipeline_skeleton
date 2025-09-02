#!/usr/bin/env bash
set -euo pipefail

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

print_status(){ echo -e "${GREEN}[BUILD]${NC} $1"; }
print_warning(){ echo -e "${YELLOW}[WARNING]${NC} $1"; }
print_error(){ echo -e "${RED}[ERROR]${NC} $1"; }

mkdir -p output

print_status "Building main application"
gcc -std=c11 -Wall -Wextra -O0 -g   -o output/analyzer   main.c   -ldl -lpthread

# List of plugins to build
PLUGINS=(logger typewriter uppercaser rotator flipper expander)

for name in "${PLUGINS[@]}"; do
  print_status "Building plugin: ${name}.so"
  gcc -std=c11 -Wall -Wextra -O0 -g -fPIC -shared     -o "output/${name}.so"     "plugins/${name}.c"     "plugins/plugin_common.c"     "plugins/sync/monitor.c"     "plugins/sync/consumer_producer.c"     -ldl -lpthread
done

print_status "Build complete"
