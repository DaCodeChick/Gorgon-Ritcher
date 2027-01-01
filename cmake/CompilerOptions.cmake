# First-party C++23 and diagnostic policy (R6-DEC-001 D1.3).
# Compiler warnings and sanitizer flags apply only to first-party targets.

function(gorgon_configure_first_party_target target)
  set_target_properties("${target}" PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
  )

  if(MSVC)
    target_compile_options("${target}" PRIVATE /W4 /permissive- /utf-8)
    if(GORGON_WARNINGS_AS_ERRORS)
      target_compile_options("${target}" PRIVATE /WX)
    endif()
  else()
    target_compile_options("${target}" PRIVATE
      -Wall
      -Wextra
      -Wpedantic
      -Wconversion
      -Wsign-conversion
      -Wshadow
    )
    if(GORGON_WARNINGS_AS_ERRORS)
      target_compile_options("${target}" PRIVATE -Werror)
    endif()
  endif()

  if(GORGON_ENABLE_SANITIZERS)
    get_target_property(target_type "${target}" TYPE)
    if(MSVC)
      target_compile_options("${target}" PRIVATE /fsanitize=address)
      if(target_type STREQUAL "EXECUTABLE")
        target_link_options("${target}" PRIVATE /fsanitize=address)
      endif()
    else()
      target_compile_options("${target}" PRIVATE
        -fsanitize=address,undefined
        -fno-omit-frame-pointer
        -fno-sanitize-recover=all
      )
      if(target_type STREQUAL "EXECUTABLE")
        target_link_options("${target}" PRIVATE -fsanitize=address,undefined)
      endif()
    endif()
  endif()
endfunction()
