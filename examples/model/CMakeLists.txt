if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.18)
  project(GecodeModelQuickstarts LANGUAGES CXX)
  find_package(Gecode CONFIG REQUIRED COMPONENTS model driver)
  set(GECODE_MODEL_LIBS Gecode::gecodemodel)
  set(GECODE_MODEL_QUICKSTART_LIBS
    Gecode::gecodemodel Gecode::gecodedriver)
else()
  set(GECODE_MODEL_LIBS gecodemodel)
  set(GECODE_MODEL_QUICKSTART_LIBS gecodemodel gecodedriver)
endif()

foreach(example IN ITEMS queens sudoku optimization lifecycle custom-optimization
    compilation-passes)
  add_executable(model-quickstart-${example} ${example}.cpp)
  target_compile_features(model-quickstart-${example} PRIVATE cxx_std_23)
  target_link_libraries(model-quickstart-${example} PRIVATE
    ${GECODE_MODEL_QUICKSTART_LIBS})
  set_property(TARGET model-quickstart-${example}
    PROPERTY FOLDER "Examples/Model")
endforeach()

# The solve quickstart links only the model library: it needs no driver.
add_executable(model-quickstart-solve solve.cpp)
target_compile_features(model-quickstart-solve PRIVATE cxx_std_23)
target_link_libraries(model-quickstart-solve PRIVATE ${GECODE_MODEL_LIBS})
set_property(TARGET model-quickstart-solve PROPERTY FOLDER "Examples/Model")
