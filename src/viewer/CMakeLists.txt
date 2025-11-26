add_executable(viewer main.cpp)

target_link_libraries(viewer
    PRIVATE
    ${OpenCV_LIBS}
    ${SQLITE3_LIBRARIES}
)

set_target_properties(viewer PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
