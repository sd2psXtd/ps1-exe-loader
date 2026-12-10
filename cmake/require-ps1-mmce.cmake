# Fails the configure step unless SDK_ROOT holds ps1-mmce 1.0.0 or newer
# (same major version).
function(require_ps1_mmce sdk_root)
    file(STRINGS "${sdk_root}/CMakeLists.txt" line REGEX "^project\\(ps1_mmce VERSION ")
    string(REGEX MATCH "VERSION ([0-9]+\\.[0-9]+\\.[0-9]+)" found "${line}")
    set(version "${CMAKE_MATCH_1}")
    if(NOT version OR version VERSION_LESS 1.0.0 OR NOT version VERSION_LESS 2.0.0)
        message(FATAL_ERROR "ps1-mmce 1.x (1.0.0 or newer) is required in ${sdk_root}; found '${version}'")
    endif()
    message(STATUS "ps1-mmce ${version}: ${sdk_root}")
endfunction()
