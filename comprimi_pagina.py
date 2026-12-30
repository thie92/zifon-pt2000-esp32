"""Comprime pagina/index.html in src/pagina.h. PlatformIO lo esegue da solo prima di compilare."""
import gzip, os
try:
    Import("env")
    os.chdir(env["PROJECT_DIR"])
except NameError:
    pass
z = gzip.compress(open("pagina/index.html", "rb").read(), 9, mtime=0)
with open("src/pagina.h", "w") as f:
    f.write("// Creata da comprimi_pagina.py: non modificare a mano\n#pragma once\n#include <Arduino.h>\nconst size_t PAGINA_LUNGA = %d;\nconst uint8_t PAGINA[] PROGMEM = {\n" % len(z))
    for i in range(0, len(z), 24):
        f.write(",".join(map(str, z[i:i + 24])) + ",\n")
    f.write("};\n")
