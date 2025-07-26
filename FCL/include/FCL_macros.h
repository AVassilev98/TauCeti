#pragma once

#define FCL_STRINGIFY(str) #str

#define CAT(a, b) a##b

#define PASTE(a, b) CAT(a, b)

#define JOIN(prefix, name) PASTE(prefix, PASTE(_, name))

#define FCL_NAME_GEN(prefix, type, name) JOIN(JOIN(prefix, type), name)

#define FCL_KV_NAME_GEN(prefix, keyType, valueType, name) JOIN(JOIN(prefix, JOIN(keyType, valueType)), name)