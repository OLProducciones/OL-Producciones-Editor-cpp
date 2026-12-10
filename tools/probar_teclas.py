# Revisa el mapa de teclas del programa sin abrirlo: que ninguna tecla este dos veces,
# que cada menu tenga su letra, que esas letras no choquen con las teclas con Alt,
# y que cada tecla publicada en la lista de comandos llegue de verdad a su comando
# (acelerador o manejador que gana primero), no a otro.
import os, re, sys
# la ruta sale del propio archivo: sirve en cualquier computadora
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'app', 'main.cpp'), encoding='utf-8').read()
ok = fallas = 0
def check(nombre, bien, detalle=""):
    global ok, fallas
    if bien: ok += 1; print("OK   " + nombre)
    else: fallas += 1; print("FALLA " + nombre + ("  " + detalle if detalle else ""))

blk = src[src.index('static std::vector<Accion> acciones()'):]
blk = blk[:blk.index('return a;')]
pares = re.findall(r'\{L"([^"]*)",\s*L"([^"]*)"', blk)
acciones = re.findall(r'\{L"([^"]*)",\s*L"([^"]*)",\s*\[\]\s*\{\s*([A-Za-z_0-9]+)\(', blk)
check("la lista de comandos tiene mas de 100 entradas", len(pares) > 100, str(len(pares)))

teclas, dup = {}, []
for nom, te in pares:
    if te.lower().startswith('menú') or te == 'cadena de efectos':
        continue
    if te in teclas: dup.append(te + " (" + teclas[te] + " y " + nom + ")")
    teclas[te] = nom
check("ninguna tecla esta asignada dos veces", not dup, "; ".join(dup))

check("el ruteo de la pista es Control I", any(n == 'Ruteo de la pista' and t == 'Control I' for n, t in pares))
check("el inicio del bucle sigue en I", any('inicio del bucle' in n and t == 'I' for n, t in pares))
check("el final del bucle sigue en O", any('final del bucle' in n and t == 'O' for n, t in pares))

mb = re.search(r'AppendMenuW\(mb[^\n]*', src).group(0)
letras = re.findall(r'&([A-Za-z])', mb)
check("los cinco menus tienen letra", len(letras) == 5, str(letras))
check("las letras de menu no se repiten", len(set(l.lower() for l in letras)) == 5, str(letras))
check("el orden de los menus es Archivo, Edicion, Clip, Pistas, Ayuda",
      [l.upper() for l in letras] == ['A', 'E', 'C', 'T', 'Y'], str(letras))
manejadores = sorted(set(re.findall(r"if \(wp == '([A-Z])'\) \{ abrir_menu\(", src)))
check("los cinco menus se abren con Alt y su letra", len(manejadores) == 5, str(manejadores))
check("cada letra de menu tiene su manejador", set(l.upper() for l in letras) == set(manejadores),
      "menu " + str(sorted(l.upper() for l in letras)) + " vs manejadores " + str(manejadores))
alt_acc = {t.split()[-1] for t in teclas if t.startswith('Alt ') and 'Control' not in t and 'Mayúsculas' not in t}
check("ninguna tecla con Alt choca con un menu", not (set(manejadores) & alt_acc), str(sorted(set(manejadores) & alt_acc)))
check("Alt T abre Pistas y no dispara tomas", 'T' in manejadores and not any(t.startswith('Alt T') for t in teclas))

# --- cada tecla publicada tiene que llegar a su comando ---
MAPA = {'ALT': 'MENU'}
accel_txt = re.search(r'ACCEL ac\[\] = \{(.*?)\};', src, re.S).group(1)
accel = []
for m in re.finditer(r"\{([^}]*)\}", accel_txt):
    mods = {MAPA.get(x, x) for x in re.findall(r'F(CONTROL|SHIFT|ALT)\b', m.group(1))}
    vk = re.search(r"'(.)'", m.group(1)) or re.search(r"VK_(\w+)", m.group(1))
    mid = re.search(r'(M_[A-Z_0-9]+)', m.group(1)).group(1)
    accel.append((frozenset(mods), vk.group(1), mid))
idcmd = dict(re.findall(r'case (M_[A-Z_0-9]+):\s*([A-Za-z_0-9]+)\(', src))
man = []
for n, ln in enumerate(src.splitlines(), 1):
    if 'WM_KEYDOWN' not in ln: continue
    cond = ln.split('{')[0]   # solo la condicion del if, no lo que hace adentro
    exige = {MAPA.get(x, x) for x in re.findall(r'(?<!!)\(GetKeyState\(VK_(CONTROL|SHIFT|MENU)\) & 0x8000\)', cond)}
    niega = {MAPA.get(x, x) for x in re.findall(r'!\(GetKeyState\(VK_(CONTROL|SHIFT|MENU)\) & 0x8000\)', cond)}
    cmd = re.search(r'\{\s*([A-Za-z_0-9]+)\(', ln)
    cmd = cmd.group(1) if cmd else '?'
    for mm in re.finditer(r"wp == '([A-Z0-9])'", cond):
        man.append((n, mm.group(1), exige, niega, cmd))
    for mv in re.finditer(r'wp == (VK_(?:SPACE|DELETE|RETURN))', cond):
        man.append((n, mv.group(1)[3:], exige, niega, cmd))
def combo(te):
    p = te.split(); mods = set()
    for x in p[:-1]:
        if x == 'Control': mods.add('CONTROL')
        if x == 'Alt': mods.add('MENU')
        if x == 'Mayúsculas': mods.add('SHIFT')
    return p[-1], frozenset(mods)
problemas, revisadas = [], 0
for nom, te, esperado in acciones:
    if not re.fullmatch(r'((Control|Alt|Mayúsculas) ?)*[A-Z0-9]', te): continue
    revisadas += 1
    letra, mods = combo(te)
    acc = [a for a in accel if a[0] == mods and a[1] == letra]
    if acc:
        real = idcmd.get(acc[0][2], '?')
        if real != esperado: problemas.append(f"{te}: el acelerador {acc[0][2]} hace {real} y no {esperado}")
        continue
    ganador = None
    for n, l, exige, niega, cmd in man:
        if l != letra or not exige <= mods or (niega & mods): continue
        ganador = (n, cmd); break
    if ganador is None: problemas.append(f"{te} ({nom}): ninguna linea atiende esa combinacion")
    elif ganador[1] != esperado: problemas.append(f"{te} ({nom}): gana la linea {ganador[0]} con {ganador[1]} y no {esperado}")
check("cada tecla publicada llega a su comando", not problemas, "; ".join(problemas))
check("se revisaron todas las teclas de letra o numero", revisadas >= 40, str(revisadas))


# --- cada item de menu tiene que ejecutar algo ---
ids_menu = set(re.findall(r'AppendMenuW\((?:a|p|y|e|cl),\s*MF_STRING,\s*(M_[A-Z_0-9]+)', src))
casos = set(re.findall(r'case (M_[A-Z_0-9]+):', src))
check("cada item de menu ejecuta algo al elegirlo", not (ids_menu - casos), str(sorted(ids_menu - casos)))
check("el menu tiene sus items", len(ids_menu) >= 60, str(len(ids_menu)))


# --- las teclas que anuncia la ayuda hablada de F1 tienen que existir ---
ay = src[src.index('static void ayuda() {'):]
texto_ayuda = re.search(r'decir\(L"(.*)"\);', ay, re.S).group(1)
mencion = {}
for m in re.finditer(r'((?:Control|Alt|Mayúsculas)\s+)+([A-Z0-9])\b', texto_ayuda):
    mods = {MAPA.get(x, x) for x in ('CONTROL' if 'Control' in m.group(0) else '', 'ALT' if 'Alt' in m.group(0) else '', 'SHIFT' if 'Mayúsculas' in m.group(0) else '') if x}
    letra = m.group(2)
    vale = (letra in manejadores and mods == {'MENU'}) or any(a[0] == frozenset(mods) and a[1] == letra for a in accel) \
           or any(l == letra and ex <= frozenset(mods) and not (ni & frozenset(mods)) for _, l, ex, ni, _ in man)
    mencion[m.group(0).strip()] = vale
malas = [k for k, v in mencion.items() if not v]
check("cada tecla que anuncia la ayuda de F1 existe", not malas, str(malas))
check("la ayuda de F1 nombra teclas con modificador", len(mencion) >= 25, str(len(mencion)))

# --- la etiqueta del menu dice una tecla: esa tecla tiene que hacer lo mismo que el item ---
def resolver(letra, mods):
    for a in accel:
        if a[0] == mods and a[1] == letra: return idcmd.get(a[2], '?')
    candidatos = [c for _, l, ex, ni, c in man if l == letra and ex <= mods and not (ni & mods)]
    if letra in ('SPACE', 'DELETE'):
        # Espacio y Suprimir tienen casos especiales (por ejemplo, cortar la grabación): vale cualquiera
        return 'cualquiera'
    return candidatos[0] if candidatos else None
desfase, con_tecla = [], 0
for m in re.finditer(r'AppendMenuW\((?:a|p|y|e|cl),\s*MF_STRING,\s*(M_[A-Z_0-9]+),\s*L"([^"]*)"', src):
    mid, etiqueta = m.group(1), m.group(2)
    if '\\t' not in etiqueta: continue
    con_tecla += 1
    tecla = etiqueta.split('\\t')[1].strip()
    if tecla == 'Alt+F4': continue   # tecla del sistema, la maneja Windows
    if tecla == 'Espacio': continue  # su manejador es un bloque de varias lineas (reproducir o cortar la grabacion)
    mods = set(); letra = None
    for parte in [x.strip() for x in tecla.split('+') if x.strip()]:
        if parte in ('Ctrl', 'Control'): mods.add('CONTROL')
        elif parte == 'Alt': mods.add('MENU')
        elif parte in ('Shift', 'Mayús'): mods.add('SHIFT')
        else: letra = {'Suprimir': 'DELETE', 'Espacio': 'SPACE'}.get(parte, parte)
    if letra is None: continue
    real = resolver(letra, frozenset(mods))
    esperado_menu = idcmd.get(mid, '?')
    if real == 'cualquiera':
        real = esperado_menu if any(c == esperado_menu for _, l, ex, ni, c in man if l == letra) else '?'
    if real != esperado_menu:
        desfase.append(tecla + " -> " + str(real) + " y el item hace " + str(idcmd.get(mid, '?')))
check("la tecla que muestra el menu hace lo mismo que el item", not desfase, "; ".join(desfase))
check("el menu muestra teclas en sus etiquetas", con_tecla >= 10, str(con_tecla))

# --- lo que la lista de comandos dice que esta en un menu, esta en ese menu ---
menus_items = {}
for var, nombre in [('a', 'Archivo'), ('e', 'Edición'), ('cl', 'Clip'), ('p', 'Pistas'), ('y', 'Ayuda')]:
    ids = re.findall(r'AppendMenuW\(' + var + r',\s*MF_STRING,\s*(M_[A-Z_0-9]+)', src)
    menus_items[nombre] = {idcmd.get(i, '?') for i in ids}
falsos = []
for nom, te, esperado in acciones:
    if not te.lower().startswith('menú'): continue
    menu = te.split()[-1]
    if menu in menus_items and esperado not in menus_items[menu]:
        falsos.append(nom + " dice menú " + menu)
check("lo que la lista de comandos ubica en un menu esta en ese menu", not falsos, "; ".join(falsos))


# --- cada ventana de deslizadores tiene que dejar un aviso al cerrar ---
ventanas, sin_aviso = 0, []
for parte in re.split(r'\nstatic void ', src):
    if 'ventana_deslizadores' not in parte: continue
    ventanas += 1
    cuerpo = parte[:parte.find('\nstatic ')] if '\nstatic ' in parte else parte
    cola = cuerpo[cuerpo.index('ventana_deslizadores'):]
    if 'decir(' not in cola and 'tras_editar(' not in cola:
        sin_aviso.append(parte.split('(')[0])
check("cada ventana de deslizadores deja un aviso al cerrar", not sin_aviso, ", ".join(sin_aviso))
check("el programa tiene sus ventanas de deslizadores", ventanas >= 35, str(ventanas))


# --- los dialogos de nombre tienen que avisar si se cancelan ---
lineas_nombre = [ln for ln in src.splitlines() if 'pedir_texto(' in ln]
sin_aviso_nombre = [ln.strip()[:70] for ln in lineas_nombre if 'decir(' not in ln]
check("cada dialogo de nombre avisa cuando se cancela", not sin_aviso_nombre, "; ".join(sin_aviso_nombre))
check("el programa pide nombres en varios lados", len(lineas_nombre) >= 3, str(len(lineas_nombre)))


# --- ninguna funcion que recibe una pista la usa sin validar (evita cierres inesperados) ---
sin_guardia = []
for parte in re.split(r'\nstatic ', src):
    cab = parte.split('\n')[0]
    if not re.search(r'\((?:[^)]*)\bint pi\b', cab): continue
    cuerpo = parte[:parte.find('\nstatic ')] if '\nstatic ' in parte else parte
    if 'g_pr.pistas[pi]' not in cuerpo: continue
    if re.search(r'pi\s*<\s*0|pi\s*>=\s*\(int\)g_pr\.pistas\.size\(\)|ok_idx', cuerpo): continue
    sin_guardia.append(cab[:60])
check("ninguna funcion usa una pista sin validar el indice", not sin_guardia, "; ".join(sin_guardia))


# --- ninguna ventana gasta un paso de deshacer antes de que el usuario cambie algo ---
malos_paso = []
for parte in re.split(r'\nstatic ', src):
    cab = parte.split('\n')[0]
    if 'ventana_deslizadores(' not in parte: continue
    if 'toca()' in parte: continue
    visto = False
    for ln in parte.split('\n'):
        if 'ventana_deslizadores(' in ln: visto = True
        if not visto and re.match(r'    g_ed\.guardar_estado\(\);', ln):
            malos_paso.append(cab[:60]); break
check("ninguna ventana gasta un paso de deshacer sin cambios", not malos_paso, "; ".join(malos_paso))

print("\nRESULTADO: %d ok, %d fallas" % (ok, fallas))
sys.exit(1 if fallas else 0)
