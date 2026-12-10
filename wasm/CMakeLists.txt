add_executable(aribcaption_wasm bindings.cpp)
target_link_libraries(aribcaption_wasm PRIVATE aribcaption::aribcaption)
target_compile_features(aribcaption_wasm PRIVATE cxx_std_17)
target_compile_options(aribcaption_wasm PRIVATE -fexceptions)
target_link_options(aribcaption_wasm PRIVATE
    -fexceptions
    --bind
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sEXPORT_NAME=createAribcaptionModule
    -sALLOW_MEMORY_GROWTH=1
    -sENVIRONMENT=web,worker,node
    -sFORCE_FILESYSTEM=1
    -sEXPORTED_RUNTIME_METHODS=FS
)
set_target_properties(aribcaption_wasm PROPERTIES SUFFIX ".mjs")
configure_file(aribcaption.mjs aribcaption.mjs COPYONLY)
configure_file(demo.html demo.html COPYONLY)
configure_file(aribcaption.d.mts aribcaption.d.mts COPYONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/aribcaption_wasm.mjs"
              "${CMAKE_CURRENT_BINARY_DIR}/aribcaption_wasm.wasm"
              aribcaption.mjs aribcaption.d.mts demo.html README.md DESTINATION share/libaribcaption/wasm)
