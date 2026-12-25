# Broad low-end performance benchmark for OpenCPN hot paths.
# Builds a standalone executable linked against the model sources plus the
# GUI/geographic projection sources that can run headless without a GL context.

add_executable(opencpn_perf_bench
  ocpn_perf_bench.cpp
  ${CMAKE_SOURCE_DIR}/gui/src/viewport.cpp
  ${CMAKE_SOURCE_DIR}/gui/src/ocpn_region.cpp
  ${CMAKE_SOURCE_DIR}/gui/src/shapefile_basemap.cpp
  ${CMAKE_SOURCE_DIR}/gui/src/s57obj.cpp
)

target_compile_definitions(opencpn_perf_bench PRIVATE
  ocpnUSE_GL
  ocpnUSE_GLSL
  ocpnUSE_SVG
  ocpnUSE_wxBitmapBundle
  __OCPN_USE_GLEW__
  __WXGTK3__
  __WXGTK__
  BENCH_CONFIG="${CMAKE_SOURCE_DIR}/test/testdata/opencpn.conf"
  CMAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_include_directories(opencpn_perf_bench BEFORE PRIVATE
  ${CMAKE_SOURCE_DIR}/gui/include/gui
  ${CMAKE_SOURCE_DIR}/gui/include
  ${CMAKE_SOURCE_DIR}/include
  ${CMAKE_SOURCE_DIR}/resources
  ${CMAKE_SOURCE_DIR}/gui/src/mbtiles
  ${CMAKE_SOURCE_DIR}/gui/src/s57/include
  ${CMAKE_SOURCE_DIR}/model/include
  ${CMAKE_SOURCE_DIR}/libs/geoprim/src
  ${CMAKE_SOURCE_DIR}/libs/sqlite/include
  ${CMAKE_SOURCE_DIR}/libs/s57-charts/include
  ${CMAKE_SOURCE_DIR}/libs/texcmp/squish
  ${CMAKE_SOURCE_DIR}/libs/mipmap/include
  ${CMAKE_SOURCE_DIR}/libs/gdal/include
  ${CMAKE_SOURCE_DIR}/libs/gdal/include/gdal
  ${CMAKE_BINARY_DIR}/include
)

target_link_libraries(opencpn_perf_bench PRIVATE
  ocpn::model-src
  ocpn::gl-headers
  ocpn::shapefile_cpp
  ocpn::tinyxml
  GLU_static
  ${wxWidgets_LIBRARIES}
)

if (NOT "${ENABLE_SANITIZER}" STREQUAL "none")
  target_link_libraries(opencpn_perf_bench PRIVATE -fsanitize=${ENABLE_SANITIZER})
endif ()

# Always benchmark optimized code, even if the tree is configured debug.
target_compile_options(opencpn_perf_bench PRIVATE -O3 -DNDEBUG)

set_target_properties(opencpn_perf_bench PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bench
)
