#!/bin/bash
# consola.sh - comprobar, enviar UNA vez, copiar resultados y parar un programa de diagnostico en la consola del usuario.
#   consola.sh estado --config consola.env
#   consola.sh enviar --config consola.env --elf F --suma SHA256 --carpeta DIR --juego abierto|cerrado [--etiqueta T]
#                     [--minutos 45] [--sin-archivo para.txt] [--ensayo]
#   consola.sh copiar --config consola.env --carpeta DIR archivo...
#   consola.sh parar  --config consola.env archivo
#   consola.sh esperar --config consola.env --carpeta DIR   (sale cuando el juego se cierra o falla, y dice como)
#   consola.sh guardia --config consola.env --carpeta DIR   (la lanza enviar; a mano, solo para retomar una cortada)
#   consola.sh vigilar --config consola.env --carpeta DIR --patron REGEX   (sale cuando aparece en el registro o al terminar)
set -uo pipefail
{ # bash lee los guiones a trozos: entre llaves lo lee entero antes de empezar, y editarlo no rompe un envio en marcha
orden=${1:-}; [ $# -gt 0 ] && shift
config= elf= suma= carpeta= juego= etiqueta= minutos=45 sin_archivo= patron= ensayo=0 resto=()
while [ $# -gt 0 ]; do
  case $1 in
    --ensayo) ensayo=1; shift; continue ;;
    --config|--elf|--suma|--carpeta|--juego|--etiqueta|--minutos|--sin-archivo|--patron)
      [ $# -ge 2 ] || { echo "falta el valor de $1" >&2; exit 2; }
      n=${1#--}; printf -v "${n//-/_}" '%s' "$2"; shift 2 ;;
    --*) echo "opcion desconocida: $1" >&2; exit 2 ;;
    *) resto+=("$1"); shift ;;
  esac
done
no() { echo "NO: $*"; exit 1; }
[ -f "$config" ] || no "falta --config"
PUERTO_CARGA=9021 PUERTO_REGISTRO=3232 PUERTO_FTP=2121 TACHAR= PROHIBIDOS=
# la vigilancia, en segundos: entre miradas, tras el cierre, sin que conteste, sin que se abra el juego, registro callado...
CADA=15 REPOSO=30 SIN_RESPUESTA=900 SIN_ABRIR=900 CALLADO=120 REINTENTO=2 PRIMER_DATO=15
MARGEN=4 # miradas de antes del cierre que entran en cierre.log: el fallo se escribe antes de que el juego figure cerrado
CIERRE= # archivos de la consola que se copian cuando se cierra el juego
ERRORES=/system_data/priv/error/history VOLCADOS=/devlog/system/sce_coredumps.0
# shellcheck disable=SC1090
source "$config"
: "${HOST:?falta HOST}" "${TITULO:?falta TITULO}" "${CARPETA_CONSOLA:?falta CARPETA_CONSOLA}"
FTP=ftp://$HOST:$PUERTO_FTP

# 0 = abierto, 1 = cerrado, 2 = la consola no contesta: no contestar no es estar cerrado
juego_abierto() {
  local l; l=$(curl -s --max-time 8 "$FTP/mnt/sandbox/") && [ -n "$l" ] || return 2
  grep -q "$TITULO" <<<"$l"
}
puerto() { nc -z -G 3 "$HOST" "$1" >/dev/null 2>&1; }
prohibidos() { local p; for p in $PROHIBIDOS; do puerto "$p" && { echo "$p"; return 0; }; done; return 1; }
hay_archivo() { curl -s --max-time 8 "$FTP$CARPETA_CONSOLA/" | awk '{print $NF}' | tr -d '\r' | grep -qxF "$1"; }
tacha() { local a=() i; for i in $TACHAR; do a+=(-e "s/$i/$(printf '%*s' ${#i} '' | tr ' ' X)/g"); done
          if [ ${#a[@]} -gt 0 ]; then sed -l "${a[@]}"; else cat; fi; }

espera_cerrado() { # tres veces seguidas cerrado, para no confundir un corte de red con un cierre
  local n=0 fin=$(( $(date +%s) + minutos * 60 ))
  while [ "$(date +%s)" -lt $fin ]; do
    juego_abierto; [ $? -eq 1 ] && n=$((n + 1)) || n=0
    [ $n -ge 3 ] && return 0
    sleep 4
  done
  return 1
}

# El registro del sistema se vacia al leerlo: el puerto no se toca nunca "para mirar", y quien conecta lo guarda desde el primer byte.
nombres() { awk '{print $NF}' | sort; } # solo el nombre: mirar el historial en la consola cambia los archivos de error antiguos
lista() { curl -s --max-time 8 "$FTP$1/" | tr -d '\r' | awk '$NF != "." && $NF != ".."' | sort; }
nota() { echo "$(date +%H:%M:%S) $*" >> "$carpeta/guardia.txt"; }
duerme() { sleep "$1" & wait $!; } # asi una orden de parar no espera a que acabe
lee_registro() { # en su propio grupo de procesos, para poder pararlo entero; si se corta, vuelve a conectar
  set -m
  { while kill -0 $$; do nc "$HOST" "$PUERTO_REGISTRO"; sleep "$REINTENTO"; done | tacha >> "$carpeta/sistema.log"; } < /dev/null 2>/dev/null &
  lector=$!
  set +m
  echo "$lector" > "$carpeta/lector.pid"
}
para_registro() { [ -z "$lector" ] || { kill -- "-$lector"; wait "$lector"; } 2>/dev/null; lector=; rm -f "$carpeta/lector.pid"; }
bytes() { wc -c < "$carpeta/sistema.log" | tr -d ' '; }
lineas() { wc -l < "$carpeta/sistema.log" | tr -d ' '; }

errores_nuevos() { # deja los archivos de error nuevos en la carpeta y una linea por cada uno en errores.txt
  local n
  for n in $(lista "$ERRORES" | nombres | comm -13 <(nombres < "$carpeta/errores.antes") -); do
    [ ! -s "$carpeta/$n" ] || continue
    curl -sf --max-time 8 "$FTP$ERRORES/$n" | tacha > "$carpeta/$n.nuevo" && [ -s "$carpeta/$n.nuevo" ] || { rm -f "$carpeta/$n.nuevo"; continue; }
    python3 -I - "$carpeta/$n.nuevo" >> "$carpeta/errores.txt" <<'PY' || { mv "$carpeta/$n.nuevo" "$carpeta/$n.ilegible"; continue; }
import datetime, json, sys
try:
    j = json.loads(open(sys.argv[1], encoding="utf-8-sig", errors="replace").read())
    t = datetime.datetime(1, 1, 1, tzinfo=datetime.timezone.utc) + datetime.timedelta(microseconds=int(j["tick"]))
    print(j.get("titleId"), j.get("shortError"), t.astimezone().strftime("%d-%m %H:%M:%S"))
except (ValueError, KeyError, TypeError, OverflowError):
    sys.exit(1)  # quiza la consola lo esta escribiendo: se vuelve a leer en la siguiente mirada
PY
    mv "$carpeta/$n.nuevo" "$carpeta/$n"; rm -f "$carpeta/$n.ilegible"
  done
  grep -q "^$TITULO " "$carpeta/errores.txt" 2>/dev/null
}

resume_cierre() { # $1 = por que ha acabado la vigilancia
  local f ilegibles; ilegibles=$(cd "$carpeta" && ls | sed -n 's/\.ilegible$//p' | tr '\n' ' ')
  if [ "$contesta" = 1 ]; then
    for f in $CIERRE; do curl -sf --max-time 30 "$FTP$f" | tacha > "$carpeta/${f##*/}"; done
    lista "$VOLCADOS" | comm -13 "$carpeta/volcados.antes" - > "$carpeta/volcados.txt"
  fi
  # el trozo desde la ultima vez que se vio el juego bien: ahi esta el cierre, diga lo que diga el registro
  tail -n "+$((marca + 1))" "$carpeta/sistema.log" > "$carpeta/cierre.log"
  { echo "$(date +%H:%M:%S) $1"
    if grep -q "^$TITULO " "$carpeta/errores.txt" 2>/dev/null; then echo "FALLO DEL JUEGO:"; grep "^$TITULO " "$carpeta/errores.txt"
    elif [ -n "$ilegibles" ]; then echo "no se sabe si el juego ha fallado: hay un error nuevo que no se puede leer"
    elif [ "$contesta" = 1 ]; then echo "sin errores nuevos del juego en la consola"
    else echo "no se sabe si el juego ha fallado: la consola no contesta"; fi
    [ -z "$ilegibles" ] || echo "no se puede leer $ilegibles"
    grep -v "^$TITULO " "$carpeta/errores.txt" 2>/dev/null | sed 's/^/error de otro programa: /'
    [ ! -s "$carpeta/volcados.txt" ] || { echo "volcados nuevos en $VOLCADOS:"; cat "$carpeta/volcados.txt"; }
    echo "programa: $(tr '\n' ' ' < "$carpeta/horas.txt" 2>/dev/null)"
    echo "registro: $(bytes) bytes en sistema.log; el cierre esta a partir de la linea $((marca + 1)), en cierre.log ($(wc -l < "$carpeta/cierre.log" | tr -d ' ') lineas)"
    # "SIGSEGV: normal" lo escribe cualquier programa del sistema al arrancar
    echo "lineas que pueden explicarlo:"
    LC_ALL=C grep -anE "SIG(SEGV|ABRT|BUS|ILL|FPE)|[Cc]oredump|[Pp]anic|[Pp]age fault|[Ee]xception|[Oo]ut of memory|titleId=\{$TITULO" "$carpeta/cierre.log" |
      grep -avE "SIGSEGV: +normal" | head -n 15 | LC_ALL=C cut -c1-200
  } > "$carpeta/cierre.txt.nuevo"
  mv "$carpeta/cierre.txt.nuevo" "$carpeta/cierre.txt"
}

guardia() { # guarda el registro hasta que el juego se cierra o falla, aunque el programa haya acabado antes
  local visto=0 cerradas=0 mudo=0 acabado=0 fin= tam=-1 quieto ahora l
  lector= contesta=1 marca=0 previas=(0) quieto=$(date +%s)
  trap 'para_registro; nota "vigilancia parada a mano"; rm -f "$carpeta/guardia.pid"; exit 1' TERM INT HUP
  lee_registro
  while [ -z "$fin" ]; do
    ahora=$(date +%s) l=$(lineas)
    juego_abierto; case $? in
      0) [ $visto = 1 ] || nota "juego abierto"; visto=1 cerradas=0 contesta=1 mudo=0 ;;
      1) cerradas=$((cerradas + 1)) contesta=1 mudo=0 ;;
      *) contesta=0 cerradas=0; [ $mudo != 0 ] || { mudo=$ahora; nota "la consola no contesta"; }
         [ $((ahora - mudo)) -lt "$SIN_RESPUESTA" ] || fin="la consola no contesta desde hace $((ahora - mudo)) s" ;;
    esac
    [ $contesta = 0 ] || ! errores_nuevos || fin="el juego ha fallado"
    [ $contesta = 0 ] || [ $cerradas -gt 0 ] || [ -n "$fin" ] || { previas=("${previas[@]:$((${#previas[@]} >= MARGEN))}" "$l"); marca=${previas[0]}; }
    [ $visto = 0 ] || [ $cerradas -lt 3 ] || fin=${fin:-"el juego se ha cerrado"}
    if [ $visto = 0 ] && grep -q terminada "$carpeta/horas.txt" 2>/dev/null; then
      [ $acabado != 0 ] || acabado=$ahora
      [ $((ahora - acabado)) -lt "$SIN_ABRIR" ] || fin=${fin:-"el juego no se ha abierto"}
    fi
    if [ "$(bytes)" != "$tam" ]; then tam=$(bytes) quieto=$ahora
    elif [ $contesta = 1 ] && [ $((ahora - quieto)) -ge "$CALLADO" ]; then # una conexion muerta no avisa: se abre otra
      nota "registro callado: conecto otra vez"; para_registro; lee_registro; quieto=$ahora
    fi
    [ -n "$fin" ] || duerme "$CADA"
  done
  nota "$fin"
  [ $contesta = 0 ] || { duerme "$REPOSO"; errores_nuevos; } # la consola tarda en apuntar el error, y sus ultimas lineas son las que importan
  para_registro
  resume_cierre "$fin"
  rm -f "$carpeta/guardia.pid"
}
borra_intento() { # solo los archivos que ha creado este envio: si hubiera otra cosa, la carpeta se queda
  local n=0; kill "$(cat "$carpeta/guardia.pid")" 2>/dev/null
  while [ -f "$carpeta/guardia.pid" ] && [ $n -lt 40 ]; do sleep 0.25; n=$((n + 1)); done
  rm -f "$carpeta/errores.antes" "$carpeta/volcados.antes" "$carpeta/sistema.log" "$carpeta/guardia.txt"; rmdir "$carpeta"
}

case $orden in
estado)
  juego_abierto; case $? in 0) echo "juego abierto" ;; 1) echo "juego cerrado" ;; *) echo "la consola no contesta por FTP" ;; esac
  p=$(prohibidos) && echo "puerto prohibido abierto: $p" || echo "sin puertos prohibidos"
  puerto "$PUERTO_CARGA" && echo "cargador listo" || echo "cargador cerrado" ;;
enviar)
  [ -f "$elf" ] && [ -n "$suma" ] && [ -n "$carpeta" ] || no "faltan --elf, --suma o --carpeta"
  [ "$(shasum -a 256 "$elf" | cut -c1-64)" = "$suma" ] || no "la suma no coincide"
  [ ! -e "$carpeta" ] || no "ya existe $carpeta: esta prueba ya se envio"
  case $juego in
    abierto) juego_abierto || no "el juego no esta abierto" ;;
    cerrado) if [ $ensayo = 0 ]; then espera_cerrado || no "el juego no se ha cerrado en $minutos minutos"; fi ;;
    *) no "--juego abierto o cerrado" ;;
  esac
  p=$(prohibidos) && no "puerto prohibido abierto: $p"
  puerto "$PUERTO_CARGA" || no "el cargador no contesta"
  antes=$(lista "$ERRORES"); [ -n "$antes" ] || no "no se puede leer la lista de errores de la consola"
  [ -z "$sin_archivo" ] || ! hay_archivo "$sin_archivo" || no "en la consola queda $sin_archivo de otra vez"
  [ $ensayo = 0 ] || { echo "ENSAYO: todo bien, no se ha enviado nada"; exit 0; }
  mkdir "$carpeta" || no "no se puede crear $carpeta" # crea la carpeta una sola vez: es el seguro contra dos envios
  echo "$antes" > "$carpeta/errores.antes"; lista "$VOLCADOS" > "$carpeta/volcados.antes"; : > "$carpeta/sistema.log"
  # en su propia sesion: sigue aunque este guion acabe o lo paren. Y sin que el Mac se duerma por no tocarlo
  perl -MPOSIX -e 'POSIX::setsid(); exec @ARGV' caffeinate -i bash "$0" guardia --config "$config" --carpeta "$carpeta" < /dev/null > /dev/null 2>&1 &
  n=0; while [ "$(bytes)" = 0 ] && [ $n -lt $((PRIMER_DATO * 4)) ]; do sleep 0.25; n=$((n + 1)); done
  [ "$(bytes)" != 0 ] || { borra_intento; no "no llega el registro de la consola: no se ha enviado nada"; }
  date "+enviada %H:%M:%S" | tee "$carpeta/horas.txt"
  caffeinate -i nc "$HOST" "$PUERTO_CARGA" < "$elf" > "$carpeta/salida.txt" 2>&1
  date "+terminada %H:%M:%S" | tee -a "$carpeta/horas.txt"; sleep 4
  echo "sigo guardando el registro hasta que se cierre el juego"
  [ -z "$etiqueta" ] || grep -a "\[$etiqueta\]" "$carpeta/sistema.log" | sed "s/.*\[$etiqueta\] //" ;;
copiar)
  [ -d "$carpeta" ] || no "no existe $carpeta"
  for f in "${resto[@]}"; do curl -sf --max-time 60 -o "$carpeta/$f" "$FTP$CARPETA_CONSOLA/$f" && echo "copiado $f" || echo "NO copiado $f"; done
  for i in $TACHAR; do grep -laF "$i" "$carpeta"/* && echo "^ contiene un dato que hay que tachar"; done
  LC_ALL=C grep -aiE "coredump created|SIGSEGV|kernel panic" "$carpeta/sistema.log" 2>/dev/null | tail -3 | cut -c1-160
  juego_abierto && echo "juego abierto" ;;
vigilar)
  [ -d "$carpeta" ] && [ -n "$patron" ] || no "faltan --carpeta o --patron"
  vistas=$(wc -l < "$carpeta/sistema.log")
  while :; do
    l=$(tail -n +$((vistas + 1)) "$carpeta/sistema.log" | LC_ALL=C grep -aE -- "$patron" | head -5)
    [ -n "$l" ] && { date "+%H:%M:%S"; echo "$l" | cut -c1-240; exit 0; }
    grep -q terminada "$carpeta/horas.txt" && { echo "ha terminado"; exit 0; }
    sleep 5
  done ;;
esperar)
  [ -d "$carpeta" ] || no "no existe $carpeta"
  while [ ! -f "$carpeta/cierre.txt" ]; do
    kill -0 "$(cat "$carpeta/guardia.pid" 2>/dev/null)" 2>/dev/null || { sleep 2; [ -f "$carpeta/cierre.txt" ] || no "la vigilancia no esta en marcha y no hay cierre apuntado"; }
    sleep 1
  done
  cat "$carpeta/cierre.txt" ;;
guardia)
  [ -s "$carpeta/errores.antes" ] && [ -f "$carpeta/sistema.log" ] || no "en $carpeta no hay ninguna vigilancia que retomar"
  ( set -C; echo $$ > "$carpeta/guardia.pid" ) 2>/dev/null || {
    kill -0 "$(cat "$carpeta/guardia.pid")" 2>/dev/null && no "ya hay una vigilancia en marcha"; echo $$ > "$carpeta/guardia.pid"; }
  # si a la anterior la mataron de golpe, su lector sigue conectado: dos a la vez se repartirian el registro
  l=$(cat "$carpeta/lector.pid" 2>/dev/null) && pgrep -g "$l" -f consola.sh > /dev/null && kill -- "-$l"
  guardia ;;
parar)
  [ ${#resto[@]} -eq 1 ] || no "di que archivo de aviso"
  echo para | curl -sf --max-time 8 -T - "$FTP$CARPETA_CONSOLA/${resto[0]}" && echo "aviso puesto" || no "no se ha podido avisar" ;;
*) sed -n 2,11p "$0"; exit 2 ;;
esac
exit
}
