function(add_core_test target_name source_file)
    add_executable(${target_name} ${source_file})

    target_link_libraries(${target_name}
        PRIVATE
            ImageEditorCore
            Qt6::Test
    )

    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /permissive- /Zc:__cplusplus)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME ${target_name} COMMAND ${target_name})

    if(WIN32)
        get_target_property(qmake_executable Qt6::qmake IMPORTED_LOCATION)
        if(qmake_executable)
            get_filename_component(qt_bin_dir "${qmake_executable}" DIRECTORY)
            set_tests_properties(${target_name} PROPERTIES
                ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${qt_bin_dir}"
            )
        endif()
    endif()
endfunction()

add_core_test(test_image_history test_image_history.cpp)
add_core_test(test_image_transform test_image_transform.cpp)
add_core_test(test_color_curves test_color_curves.cpp)
add_core_test(test_image_processor test_image_processor.cpp)
add_core_test(test_chromatic_aberration test_chromatic_aberration.cpp)
add_core_test(test_pixel_sorting test_pixel_sorting.cpp)
add_core_test(test_dithering test_dithering.cpp)
add_core_test(test_vhs test_vhs.cpp)
add_core_test(test_jpeg_degradation test_jpeg_degradation.cpp)
add_core_test(test_pixelate test_pixelate.cpp)
