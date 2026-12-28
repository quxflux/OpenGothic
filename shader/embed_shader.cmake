# Embeds one SPIR-V file as a GothicShader definition: INPUT (.sprv), OUTPUT (.cpp), NAME (member name)
file(READ "${INPUT}" SHADER_SPRV HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," SHADER_SPRV "${SHADER_SPRV}")

file(WRITE "${OUTPUT}"
  "#include \"shader.h\"\n"
  "alignas(uint32_t) static const uint8_t SRC[] = {${SHADER_SPRV}};\n"
  "const GothicShader GothicShader::${NAME} = {reinterpret_cast<const char*>(SRC),sizeof(SRC)};\n")
