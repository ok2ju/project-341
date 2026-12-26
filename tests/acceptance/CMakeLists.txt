# One test program per ticket: the folder <ticket> becomes the program <ticket>, and each of its
# tests carries the label <ticket>, so `ctest --preset debug -L <ticket>` runs them. A new folder
# or source file needs no change here.

file(GLOB p341_ticket_dirs CONFIGURE_DEPENDS LIST_DIRECTORIES true "${CMAKE_CURRENT_SOURCE_DIR}/*")
foreach(ticket_dir IN LISTS p341_ticket_dirs)
    file(GLOB_RECURSE ticket_sources CONFIGURE_DEPENDS "${ticket_dir}/*.cpp")
    if(IS_DIRECTORY "${ticket_dir}" AND ticket_sources)
        get_filename_component(ticket "${ticket_dir}" NAME)
        p341_add_test_program(${ticket} LABELS ${ticket} SOURCES ${ticket_sources})
    endif()
endforeach()
