# Arma el instalador: pega el .exe del editor al final del instalador, con la marca OLPKG1 y el largo.
# uso: python3 tools/armar_instalador.py instalador_base.exe editor.exe salida.exe
import sys, struct
base, prog, salida = sys.argv[1], sys.argv[2], sys.argv[3]
i = open(base, 'rb').read()
p = open(prog, 'rb').read()
if len(p) < 1024:
    sys.exit('el programa es demasiado chico')
out = i + p + struct.pack('<Q', len(p)) + b'OLPKG1\0\0'
open(salida, 'wb').write(out)
print('instalador', salida, len(out), 'bytes (instalador', len(i), '+ programa', len(p), ')')
