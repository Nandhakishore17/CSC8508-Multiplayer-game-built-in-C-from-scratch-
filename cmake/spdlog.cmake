if (NOT PS5)
  set(SPDLOG_NO_EXCEPTIONS ON CACHE BOOL "Disable exceptions in spdlog" FORCE)
  set(SPDLOG_USE_STD_FORMAT OFF CACHE BOOL "Use std::format in spdlog" FORCE)
  set(SPDLOG_FMT_EXTERNAL OFF CACHE BOOL "Use external fmt for spdlog" FORCE)
  set(SPDLOG_FMT_EXTERNAL_HO OFF CACHE BOOL "Use external fmt header only for spdlog" FORCE)
  set(SPDLOG_NO_THREAD_ID ON CACHE BOOL "prevent spdlog from querying the thread id on each log call if thread id is not needed" FORCE)
  FetchContent_Declare(spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.15.3
    SYSTEM
  )
  FetchContent_MakeAvailable(spdlog)
endif()

function(link_spdlog target ACCESS)
  if(NOT PS5)
    target_link_libraries(${target} ${ACCESS} spdlog::spdlog)
  endif()
endfunction()
