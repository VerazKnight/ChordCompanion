# Embeds a text file as a NUL-terminated char array in a generated header.
#
#   cmake -DINPUT_FILE=... -DOUTPUT_FILE=... -DVARIABLE_NAME=... -P EmbedTextFile.cmake
#
# Bytes are written as hex literals, so the file may contain any characters
# and is not limited by compiler string literal lengths.

if(NOT DEFINED INPUT_FILE OR NOT DEFINED OUTPUT_FILE OR NOT DEFINED VARIABLE_NAME)
    message(FATAL_ERROR "INPUT_FILE, OUTPUT_FILE and VARIABLE_NAME are required")
endif()

get_filename_component(OUTPUT_DIR "${OUTPUT_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")

file(READ "${INPUT_FILE}" TEXT_HEX HEX)

string(REPEAT "[0-9a-fA-F]" 24 LINE_PATTERN)
string(REGEX REPLACE "(${LINE_PATTERN})" "\\1\n" TEXT_HEX "${TEXT_HEX}")
string(REGEX REPLACE "([0-9a-fA-F][0-9a-fA-F])" "0x\\1, " TEXT_BYTES "${TEXT_HEX}")

file(WRITE "${OUTPUT_FILE}"
    "#pragma once\n"
    "// Generated from ${INPUT_FILE}. Do not edit.\n\n"
    "static const char ${VARIABLE_NAME}[] = {\n"
    "${TEXT_BYTES}\n"
    "0x00 };\n"
)
