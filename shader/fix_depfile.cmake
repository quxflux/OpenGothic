# glslangValidator escapes drive letters ("C\:/path") in its depfile, which Ninja on Windows cannot parse
file(READ "${DEPFILE}" content)
string(REPLACE "\\:" ":" content "${content}")
file(WRITE "${DEPFILE}" "${content}")
