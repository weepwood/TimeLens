# Build the official SQLCipher amalgamation and use its matching public header.
# A normal vcpkg manifest build supplies OpenSSL. A local prefix is also useful
# for fully offline rebuilds or an independently preinstalled vcpkg tree.
set(TIMELENS_OPENSSL_ROOT "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}" CACHE PATH "vcpkg x64-windows prefix")
set(TIMELENS_SQLCIPHER_ARCHIVE "" CACHE FILEPATH "Optional pre-downloaded SQLCipher source tarball")
find_program(TL_NMAKE nmake REQUIRED)
find_path(TL_CRYPTO_INCLUDE openssl/crypto.h PATHS "${TIMELENS_OPENSSL_ROOT}/include" NO_DEFAULT_PATH REQUIRED)
find_library(TL_CRYPTO_LIBRARY NAMES libcrypto PATHS "${TIMELENS_OPENSSL_ROOT}/lib" NO_DEFAULT_PATH REQUIRED)
find_file(TL_CRYPTO_DLL NAMES libcrypto-3-x64.dll libcrypto-3.dll PATHS "${TIMELENS_OPENSSL_ROOT}/bin" NO_DEFAULT_PATH REQUIRED)
set(tl_cipher_version "4.22.0")
set(tl_cipher_sha "da37fa00352b7f95fbea49edbe564bceb6279ba780fe011caf6c3bf4d9807089")
set(deps "${CMAKE_BINARY_DIR}/deps")
file(MAKE_DIRECTORY "${deps}")
set(archive "${TIMELENS_SQLCIPHER_ARCHIVE}")
if(NOT archive)
    set(archive "${deps}/sqlcipher-${tl_cipher_version}.tar.gz")
    file(DOWNLOAD "https://codeload.github.com/sqlcipher/sqlcipher/tar.gz/refs/tags/v${tl_cipher_version}"
        "${archive}" EXPECTED_HASH "SHA256=${tl_cipher_sha}" TLS_VERIFY ON)
endif()
file(SHA256 "${archive}" archive_sha)
if(NOT archive_sha STREQUAL tl_cipher_sha)
    message(FATAL_ERROR "Unexpected SQLCipher source archive")
endif()
set(tl_src "${deps}/sqlcipher-${tl_cipher_version}")
if(NOT EXISTS "${tl_src}/Makefile.msc")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${deps}")
endif()
# Jimsh is part of the pinned source. No external Tcl installation is needed.
add_custom_command(OUTPUT "${tl_src}/sqlite3.c" "${tl_src}/sqlite3.h"
    COMMAND "${TL_NMAKE}" /NOLOGO /f Makefile.msc NO_TCL=1
        "EXT_FEATURE_FLAGS=-DSQLITE_HAS_CODEC -DSQLITE_TEMP_STORE=2 -DSQLITE_ENABLE_FTS5" sqlite3.c
    WORKING_DIRECTORY "${tl_src}" VERBATIM DEPENDS "${tl_src}/Makefile.msc")
# The upstream tree contains VERSION, which hides the standard <version>
# header on case-insensitive Windows file systems. Export the API header alone.
set(tl_api "${deps}/include")
add_custom_command(OUTPUT "${tl_api}/sqlite3.h"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${tl_api}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${tl_src}/sqlite3.h" "${tl_api}/sqlite3.h"
    DEPENDS "${tl_src}/sqlite3.h" VERBATIM)
add_library(timelens_cipher SHARED "${tl_src}/sqlite3.c" "${tl_api}/sqlite3.h")
set_target_properties(timelens_cipher PROPERTIES OUTPUT_NAME "TimeLens.SqlCipher")
target_compile_definitions(timelens_cipher PRIVATE
    "SQLITE_API=__declspec(dllexport)" SQLITE_HAS_CODEC SQLITE_THREADSAFE=1 SQLITE_TEMP_STORE=2
    SQLITE_EXTRA_INIT=sqlcipher_extra_init SQLITE_EXTRA_SHUTDOWN=sqlcipher_extra_shutdown
    SQLITE_ENABLE_FTS5 SQLITE_OMIT_LOAD_EXTENSION SQLITE_DQS=0 _CRT_SECURE_NO_WARNINGS)
target_include_directories(timelens_cipher PUBLIC "${tl_api}" PRIVATE "${TL_CRYPTO_INCLUDE}")
target_link_libraries(timelens_cipher PRIVATE "${TL_CRYPTO_LIBRARY}")
add_custom_command(TARGET timelens_cipher POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${TL_CRYPTO_DLL}" "$<TARGET_FILE_DIR:timelens_cipher>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${tl_src}/LICENSE.md" "$<TARGET_FILE_DIR:timelens_cipher>/SQLCipher-LICENSE.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${tl_src}/SQLITE_LICENSE.md" "$<TARGET_FILE_DIR:timelens_cipher>/SQLite-LICENSE.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${TIMELENS_OPENSSL_ROOT}/share/openssl/copyright"
        "$<TARGET_FILE_DIR:timelens_cipher>/OpenSSL-LICENSE.txt")
