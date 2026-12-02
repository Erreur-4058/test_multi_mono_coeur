#!/usr/bin/env bash
# Compile src/sieve.cpp -> web/sieve.js + web/sieve.wasm  (necessite emcc dans le PATH)
set -euo pipefail
cd "$(dirname "$0")"
em++ src/sieve.cpp -O3 -o web/sieve.js \
  -sMODULARIZE=1 -sEXPORT_NAME=createSieve \
  -sENVIRONMENT=web,worker \
  -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=2GB \
  -sEXPORTED_FUNCTIONS=_sieve_eratosthene,_sieve_wheel30,_sieve_sundaram,_count_range,_somme_range,_sort_prepare,_sort_exec,_sort_check,_sort_ptr,_sort_free,_mem_prepare,_mem_chase,_mem_scan,_mem_free \
  -sEXPORTED_RUNTIME_METHODS=cwrap,HEAPF64
echo "OK -> web/sieve.js + web/sieve.wasm"
