"""Diz se o Smart App Control deixa carregar uma DLL.

Sai com 0 se passou (mesmo que falte dependência, o que é normal fora da Unreal)
e com 2 se o Windows barrou pela política (erro 4551).
"""

import ctypes
import sys

BARRADO_PELA_POLITICA = 4551

try:
    ctypes.WinDLL(sys.argv[1])
except OSError as erro:
    if getattr(erro, "winerror", None) == BARRADO_PELA_POLITICA:
        print("barrada")
        sys.exit(2)
print("liberada")
