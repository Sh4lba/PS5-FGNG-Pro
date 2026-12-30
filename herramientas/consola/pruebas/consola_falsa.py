"""Consola de mentira en 127.0.0.1: FTP, registro del sistema y cargador. Sirve para probar consola.sh sin tocar ninguna consola.
Como la de verdad, el registro que ya se ha entregado a una conexion no se vuelve a dar a la siguiente."""
import socket, threading, time

ERRORES = "/system_data/priv/error/history"

class ConsolaFalsa:
    def __init__(self):
        self.archivos = {f"{ERRORES}/00000001.json": error_json("CE-100000-0", "PPSA01547"), "/mnt/sandbox/NPXS00001_000/x": b"",
                         "/data/prueba/integra.txt": b"hola\n"}
        self.carpetas = {"/mnt/sandbox", ERRORES}
        self.ordenes, self.enviados = [], []
        self.pendiente, self.lectores, self.max_lectores, self.conexiones_registro = b"", [], 0, 0
        self.encendida, self.registro_mudo, self.atascado = True, False, False
        self.fin_programa = threading.Event()
        self.cerrojo = threading.Lock()
        self.puertos = {}
        for nombre, f in (("ftp", self._ftp), ("registro", self._registro), ("carga", self._carga)):
            s = socket.create_server(("127.0.0.1", 0))
            self.puertos[nombre] = s.getsockname()[1]
            threading.Thread(target=self._escucha, args=(s, f), daemon=True).start()

    def _escucha(self, s, f):
        while True:
            c, _ = s.accept()
            if not self.encendida:
                c.close()
                continue
            threading.Thread(target=self._sin_ruido, args=(f, c), daemon=True).start()

    def _sin_ruido(self, f, c):
        try:
            f(c)
        except OSError:
            pass
        finally:
            c.close()

    # --- el juego y el sistema ---
    def abre_juego(self, titulo="PPSA01547"):
        self.archivos[f"/mnt/sandbox/{titulo}_000/x"] = b""
    def cierra_juego(self, titulo="PPSA01547"):
        self.archivos.pop(f"/mnt/sandbox/{titulo}_000/x", None)
    def error(self, numero, codigo, titulo="PPSA01547"):
        self.archivos[f"{ERRORES}/{numero}.json"] = error_json(codigo, titulo)

    # --- registro del sistema ---
    def escribe(self, linea):
        with self.cerrojo:
            self.pendiente += linea.encode() + b"\n"
            if self.lectores and not self.atascado and not self.registro_mudo:
                try:
                    self.lectores[-1].sendall(self.pendiente)
                    self.pendiente = b""
                except OSError:
                    pass
    def corta_registro(self):
        with self.cerrojo:
            for c in self.lectores:
                try:
                    c.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
            self.lectores = []
    def atasca_registro(self):
        """La conexion sigue abierta y no llega nada mas: solo una conexion nueva vuelve a recibir."""
        self.atascado = True
    def apaga(self):
        self.encendida = False
        self.corta_registro()

    def _registro(self, c):
        with self.cerrojo:
            self.conexiones_registro += 1
            self.atascado = False
            self._quita_muertos()
            self.lectores.append(c)
            self.max_lectores = max(self.max_lectores, len(self.lectores))
            if self.pendiente and not self.registro_mudo:
                c.sendall(self.pendiente)
                self.pendiente = b""
        while c in self.lectores:
            time.sleep(0.05)

    def _quita_muertos(self):
        """nc cierra su lado de escritura al empezar, asi que solo se nota que se ha ido al mandarle dos veces."""
        for c in list(self.lectores):
            try:
                c.sendall(b"\n"); time.sleep(0.1); c.sendall(b"\n")
            except OSError:
                self.lectores.remove(c)
    def vivos(self):
        with self.cerrojo:
            self._quita_muertos()
            return len(self.lectores)

    # --- cargador: lee el programa entero y cierra cuando "termina" ---
    def _carga(self, c):
        datos = b""
        while (b := c.recv(65536)):
            datos += b
        if not datos:
            return  # una mirada al puerto, sin programa
        self.enviados.append(datos)
        self.fin_programa.wait(60)

    # --- FTP: lo justo para curl ---
    def _ftp(self, c):
        f, datos, carpeta = c.makefile("rwb", 0), None, "/"
        di = lambda t: f.write(t.encode() + b"\r\n")
        di("220 consola falsa")
        while (l := f.readline()):
            if not self.encendida:
                return
            orden, _, arg = l.decode().strip().partition(" ")
            orden = orden.upper()
            self.ordenes.append((orden, arg))
            ruta = arg if arg.startswith("/") else f"{carpeta.rstrip('/')}/{arg}"
            if orden == "USER": di("230 dentro")
            elif orden == "PWD": di('257 "/"')
            elif orden == "CWD": carpeta = ruta.rstrip("/") or "/"; di("250 bien")
            elif orden == "TYPE": di("200 bien")
            elif orden == "EPSV":
                datos = socket.create_server(("127.0.0.1", 0)); di(f"229 bien (|||{datos.getsockname()[1]}|)")
            elif orden in ("LIST", "RETR", "STOR"):
                if orden == "RETR" and ruta not in self.archivos:
                    di("550 no esta"); continue
                if orden == "LIST" and not self._lista(carpeta) and carpeta not in self.carpetas:
                    di("550 no esta"); continue
                di("150 va"); d, _ = datos.accept()
                if orden == "LIST": d.sendall(self._lista(carpeta))
                elif orden == "RETR": d.sendall(self.archivos[ruta])
                else: self.archivos[ruta] = b"".join(iter(lambda: d.recv(4096), b""))
                d.close(); datos.close(); di("226 hecho")
            elif orden == "SIZE" and ruta in self.archivos: di(f"213 {len(self.archivos[ruta])}")
            elif orden == "QUIT": di("221 adios"); return
            else: di("502 no")

    def _lista(self, carpeta):
        vistos = {}
        for r, b in list(self.archivos.items()):
            if r.startswith(carpeta.rstrip("/") + "/"):
                n, _, resto = r[len(carpeta.rstrip("/")) + 1:].partition("/")
                vistos[n] = f"drwxrwxr-x 9 0 0 448 Dec 28 21:53 {n}" if resto else f"-rw-r--r-- 1 0 0 {len(b)} Dec 29 21:17 {n}"
        return "".join(v + "\r\n" for v in vistos.values()).encode()

def error_json(codigo, titulo):
    return b"\xef\xbb\xbf" + ('{"shortError":"%s","titleId":"%s","tick":63934175836253000,"messageBuffer":"Se ha producido un problema 12ab34cd"}' % (codigo, titulo)).encode()
