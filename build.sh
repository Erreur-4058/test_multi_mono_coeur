#!/usr/bin/env bash
# Compile src/sieve.cpp -> web/sieve.js + web/sieve.wasm  (necessite emcc dans le PATH)
set -euo pipefail
cd "$(dirname "$0")"
em++ src/sieve.cpp -O3 -o web/sieve.js \
  -sMODULARIZE=1 -sEXPORT_NAME=createSieve \
  -sENVIRONMENT=web,worker \
  -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=2GB \
  -sEXPORTED_FUNCTIONS=_sieve_eratosthene,_sieve_wheel30,_sieve_sundaram,_count_range \
  -sEXPORTED_RUNTIME_METHODS=cwrap
echo "OK -> web/sieve.js + web/sieve.wasm"
