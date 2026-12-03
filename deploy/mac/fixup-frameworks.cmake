# SPDX-FileCopyrightText: (C) 2026 Deskflow Devs
# SPDX-License-Identifier: MIT

# Run at install time after macdeployqt, with APP_DIR (the .app) and QT_LIB_DIR set.
#
# Homebrew installs each Qt module in its own prefix. Plugins from one module (e.g. the SVG icon
# engine) link their framework through @rpath, which macdeployqt cannot resolve, so it leaves that
# framework out and the bundle only works where Homebrew Qt is installed. Copy every framework a
# bundled binary needs but the bundle lacks from QT_LIB_DIR, and point all links into the bundle.
# With a single-prefix Qt (the official installer) nothing is missing and this does nothing.

set(_fwDir "${APP_DIR}/Contents/Frameworks")

set(_changed TRUE)
while(_changed)
  set(_changed FALSE)
  file(GLOB _bins LIST_DIRECTORIES false "${APP_DIR}/Contents/MacOS/*" "${_fwDir}/*.framework/Versions/A/*"
       "${_fwDir}/*.dylib")
  file(GLOB_RECURSE _plugins LIST_DIRECTORIES false "${APP_DIR}/Contents/PlugIns/*.dylib")
  foreach(_bin IN LISTS _bins _plugins)
    execute_process(COMMAND otool -L "${_bin}" OUTPUT_VARIABLE _out ERROR_QUIET)
    # dependencies are the tab-indented lines; the first line is the binary's own path
    string(REGEX MATCHALL "\t[^\n\t ]+/[A-Za-z0-9_]+\\.framework/Versions/A/[A-Za-z0-9_]+" _deps "${_out}")
    foreach(_dep IN LISTS _deps)
      string(STRIP "${_dep}" _dep)
      if(_dep MATCHES "^/System/")
        continue()
      endif()
      string(REGEX REPLACE ".*/([A-Za-z0-9_]+)\\.framework/Versions/A/([A-Za-z0-9_]+)$" "\\1" _name "${_dep}")
      set(_inBundle "@rpath/${_name}.framework/Versions/A/${_name}")

      if(NOT EXISTS "${_fwDir}/${_name}.framework")
        if(NOT EXISTS "${QT_LIB_DIR}/${_name}.framework")
          message(WARNING "${_bin} needs ${_name}.framework, not found in ${QT_LIB_DIR}")
          continue()
        endif()
        message(STATUS "Bundling ${_name}.framework missed by macdeployqt")
        execute_process(COMMAND ditto "${QT_LIB_DIR}/${_name}.framework" "${_fwDir}/${_name}.framework"
                        COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND chmod -R u+w "${_fwDir}/${_name}.framework")
        execute_process(COMMAND install_name_tool -id "${_inBundle}" "${_fwDir}/${_name}.framework/Versions/A/${_name}"
                        ERROR_QUIET COMMAND_ERROR_IS_FATAL ANY)
        set(_changed TRUE)
      endif()

      if(NOT _dep MATCHES "^@")
        execute_process(COMMAND install_name_tool -change "${_dep}" "${_inBundle}" "${_bin}"
                        ERROR_QUIET COMMAND_ERROR_IS_FATAL ANY)
      endif()
    endforeach()

    # plain libraries from outside the system (e.g. Homebrew's libpng for QtPdf)
    string(REGEX MATCHALL "\t/[^\n\t ]+\\.dylib" _libs "${_out}")
    foreach(_lib IN LISTS _libs)
      string(STRIP "${_lib}" _lib)
      if(_lib MATCHES "^/(System|usr/lib)/")
        continue()
      endif()
      get_filename_component(_libName "${_lib}" NAME)
      if(NOT EXISTS "${_fwDir}/${_libName}")
        message(STATUS "Bundling ${_libName} missed by macdeployqt")
        file(COPY_FILE "${_lib}" "${_fwDir}/${_libName}")
        execute_process(COMMAND chmod u+w "${_fwDir}/${_libName}")
        execute_process(COMMAND install_name_tool -id "@rpath/${_libName}" "${_fwDir}/${_libName}"
                        ERROR_QUIET COMMAND_ERROR_IS_FATAL ANY)
        set(_changed TRUE)
      endif()
      execute_process(COMMAND install_name_tool -change "${_lib}" "@rpath/${_libName}" "${_bin}"
                      ERROR_QUIET COMMAND_ERROR_IS_FATAL ANY)
    endforeach()
  endforeach()
endwhile()
