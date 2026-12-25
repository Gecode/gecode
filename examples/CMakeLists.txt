#
# CMake build script for the Gecode examples.
#
# The examples build in the Gecode tree and, from an installed Gecode, as a
# standalone project.
#

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.18)
  project(GecodeExamples LANGUAGES CXX)
  find_package(Gecode CONFIG REQUIRED COMPONENTS model driver)
  set(GECODE_EXAMPLE_LIBS Gecode::gecodemodel Gecode::gecodedriver)
  set(GECODE_EXAMPLES_HAVE_SET ${Gecode_set_FOUND})
  set(GECODE_EXAMPLES_HAVE_FLOAT ${Gecode_float_FOUND})
  # GecodeConfig creates this dependency target only when the installed
  # package was built with MPFR support.
  if(Gecode_float_FOUND AND TARGET MPFR::MPFR)
    set(GECODE_EXAMPLES_HAVE_MPFR TRUE)
  else()
    set(GECODE_EXAMPLES_HAVE_MPFR FALSE)
  endif()
else()
  set(GECODE_EXAMPLE_LIBS gecodemodel gecodedriver)
  set(GECODE_EXAMPLES_HAVE_SET ${GECODE_ENABLE_SET_VARS})
  set(GECODE_EXAMPLES_HAVE_FLOAT ${GECODE_ENABLE_FLOAT_VARS})
  if(GECODE_ENABLE_FLOAT_VARS AND GECODE_ENABLE_MPFR AND MPFR_FOUND)
    set(GECODE_EXAMPLES_HAVE_MPFR TRUE)
  else()
    set(GECODE_EXAMPLES_HAVE_MPFR FALSE)
  endif()
endif()

set(GECODE_EXAMPLE_SOURCES
  all-interval.cpp
  alpha.cpp
  archimedean-spiral.cpp
  bacp.cpp
  bibd.cpp
  bin-packing.cpp
  black-hole.cpp
  car-sequencing.cpp
  cartesian-heart.cpp
  colored-matrix.cpp
  common-pattern.cpp
  crew.cpp
  crossword.cpp
  crowded-chess.cpp
  descartes-folium.cpp
  dominating-queens.cpp
  domino.cpp
  donald.cpp
  efpa.cpp
  eq20.cpp
  fifteen-puzzle.cpp
  golden-spiral.cpp
  golf.cpp
  golomb-ruler.cpp
  graph-color.cpp
  grocery.cpp
  hamming.cpp
  ind-set.cpp
  job-shop.cpp
  kakuro.cpp
  knights.cpp
  langford-number.cpp
  magic-sequence.cpp
  magic-square-partial.cpp
  magic-square.cpp
  minesweeper.cpp
  money.cpp
  multi-bin-packing.cpp
  nonogram.cpp
  open-route.cpp
  open-shop.cpp
  ortho-latin.cpp
  partition.cpp
  pentominoes.cpp
  perfect-square.cpp
  photo.cpp
  qcp.cpp
  queen-armies.cpp
  queens.cpp
  radiotherapy.cpp
  sat.cpp
  schurs-lemma.cpp
  sports-league.cpp
  steel-mill.cpp
  steiner.cpp
  sudoku-advanced.cpp
  sudoku.cpp
  tsp.cpp
  tsptw.cpp
  warehouses.cpp
  word-square.cpp)

set(GECODE_SET_EXAMPLES
  crew
  golf
  hamming
  queen-armies
  steiner)

set(GECODE_FLOAT_EXAMPLES
  cartesian-heart
  descartes-folium)

set(GECODE_MPFR_FLOAT_EXAMPLES
  archimedean-spiral
  golden-spiral)

# Every example that the configuration supports builds through this target.
add_custom_target(examples)
set_property(TARGET examples PROPERTY FOLDER "Examples")

function(gecode_add_example source_file)
  get_filename_component(example_name "${source_file}" NAME_WE)

  if(example_name IN_LIST GECODE_SET_EXAMPLES AND NOT GECODE_EXAMPLES_HAVE_SET)
    message(STATUS "Skipping example: ${example_name} (requires set variables)")
    return()
  endif()

  if(example_name IN_LIST GECODE_FLOAT_EXAMPLES AND NOT GECODE_EXAMPLES_HAVE_FLOAT)
    message(STATUS "Skipping example: ${example_name} (requires float variables)")
    return()
  endif()

  if(example_name IN_LIST GECODE_MPFR_FLOAT_EXAMPLES AND NOT GECODE_EXAMPLES_HAVE_MPFR)
    message(STATUS "Skipping example: ${example_name} (requires MPFR float support)")
    return()
  endif()

  add_executable(${example_name} "${source_file}")
  target_compile_features(${example_name} PRIVATE cxx_std_23)
  target_link_libraries(${example_name} PRIVATE ${GECODE_EXAMPLE_LIBS})
  if(MSVC)
    # Needed for some examples to prevent C1128:
    # number of sections exceeded object file format limit.
    target_compile_options(${example_name} PRIVATE /bigobj)
  endif()
  set_property(TARGET ${example_name} PROPERTY FOLDER "Examples")
  add_dependencies(examples ${example_name})
  file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/examples.txt" "${example_name}\n")
endfunction()

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/examples.txt" "")
foreach(example_source IN LISTS GECODE_EXAMPLE_SOURCES)
  gecode_add_example("${example_source}")
endforeach()

# The installed quickstarts are a standalone project of their own.
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  add_subdirectory(model)
endif()
