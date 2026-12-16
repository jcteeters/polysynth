# The WebAssembly module: the core behind a C API (wasm_api.cpp), built as
# a bare .wasm with no JavaScript glue. worklet.js loads it in an
# AudioWorklet. scripts/build-wasm.mjs builds this and copies both files
# into the portfolio site.

add_executable(polysynth_wasm wasm_api.cpp)
target_link_libraries(polysynth_wasm PRIVATE polysynth_core)
set_target_properties(polysynth_wasm PROPERTIES OUTPUT_NAME polysynth SUFFIX ".wasm")

target_link_options(polysynth_wasm PRIVATE
  --no-entry                # a library: no main()
  -sSTANDALONE_WASM         # no JavaScript glue
  -sINITIAL_MEMORY=8MB      # fixed size, so views into it stay valid
  -sALLOW_MEMORY_GROWTH=0
  -sFILESYSTEM=0
)
