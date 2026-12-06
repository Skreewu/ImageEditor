function(deploy_qt_runtime target_name)
    if(WIN32)
        get_target_property(qmake_executable Qt6::qmake IMPORTED_LOCATION)
        get_filename_component(qt_bin_dir "${qmake_executable}" DIRECTORY)
        find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${qt_bin_dir}")

        if(WINDEPLOYQT_EXECUTABLE)
            add_custom_command(TARGET ${target_name} POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --no-translations
                    --no-system-d3d-compiler
                    --no-opengl-sw
                    "$<TARGET_FILE:${target_name}>"
                COMMENT "Deploying Qt6 runtime libraries"
            )
        endif()
    endif()
endfunction()
