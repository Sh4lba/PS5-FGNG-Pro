"""Prueba de consola.sh contra una consola de mentira. No toca ninguna consola.   python3 prueba_vigilancia.py"""
import hashlib, pathlib, subprocess, sys, tempfile, time, unittest
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from consola_falsa import ERRORES, ConsolaFalsa

GUION = pathlib.Path(__file__).resolve().parent.parent / "consola.sh"
IDENTIFICADOR = "12ab34cd"

class Vigilancia(unittest.TestCase):
    def setUp(self):
        self.c = ConsolaFalsa()
        self._d = tempfile.TemporaryDirectory()
        self.d = pathlib.Path(self._d.name)
        self.carpeta, self.elf = self.d / "registro", self.d / "x.elf"
        self.elf.write_bytes(b"programa")
        self.suma = hashlib.sha256(b"programa").hexdigest()
        self.tiempos = dict(CADA=0.2, REPOSO=1, SIN_RESPUESTA=3, SIN_ABRIR=3, CALLADO=60, REINTENTO=0.2, PRIMER_DATO=3)
        self.c.escribe("linea guardada antes de conectar")

    def tearDown(self):
        self.c.fin_programa.set()
        pid = self.carpeta / "guardia.pid"
        if pid.exists():
            subprocess.run(["kill", pid.read_text().strip()], capture_output=True)
            self.espera(lambda: not pid.exists(), 8)
        sueltos = lambda: subprocess.run(["pgrep", "-f", str(self.d)], capture_output=True, text=True).stdout.split()
        limpio = self.espera(lambda: not sueltos(), 8)
        for p in sueltos():
            subprocess.run(["kill", p])
        self._d.cleanup()
        self.assertTrue(limpio, "quedan procesos sueltos")

    def config(self):
        p = self.c.puertos
        t = "\n".join(f"{k}={v}" for k, v in self.tiempos.items())
        f = self.d / "consola.env"
        f.write_text(f'HOST=127.0.0.1\nTITULO=PPSA01547\nCARPETA_CONSOLA=/data/prueba\nTACHAR="{IDENTIFICADOR}"\nPUERTO_FTP={p["ftp"]}\n'
                     f'PUERTO_REGISTRO={p["registro"]}\nPUERTO_CARGA={p["carga"]}\nCIERRE="/data/prueba/otro.log"\n{t}\n')
        return str(f)

    def orden(self, *a, plazo=30):
        return subprocess.run(["bash", str(GUION), a[0], "--config", self.config(), *map(str, a[1:])], capture_output=True, text=True, timeout=plazo)

    def envia(self, juego="cerrado", *mas):
        return subprocess.Popen(["bash", str(GUION), "enviar", "--config", self.config(), "--elf", str(self.elf), "--suma", self.suma, "--carpeta",
                                 str(self.carpeta), "--juego", juego, *mas], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

    def espera(self, f, plazo=20):
        fin = time.time() + plazo
        while time.time() < fin:
            if f():
                return True
            time.sleep(0.05)
        return False

    def lee(self, n):
        f = self.carpeta / n
        return f.read_text(errors="replace") if f.exists() else ""

    def en_marcha(self, juego="abierto"):
        """Programa enviado, juego abierto y visto, y programa terminado: lo que pasa despues es lo que antes se perdia."""
        self.c.abre_juego() if juego == "abierto" else None
        e = self.envia(juego)
        self.assertTrue(self.espera(lambda: self.c.enviados), e.poll() is not None and e.stdout.read())
        self.c.abre_juego()
        self.assertTrue(self.espera(lambda: "juego abierto" in self.lee("guardia.txt")))
        self.c.escribe("[integra] fin")
        self.c.fin_programa.set()
        self.assertEqual(e.wait(20), 0)
        e.stdout.close()
        self.assertIn("terminada", self.lee("horas.txt"))
        self.assertEqual(self.lee("cierre.txt"), "", "no se ha cerrado nada todavia")

    def cierre(self, plazo=20):
        r = self.orden("esperar", "--carpeta", self.carpeta, plazo=plazo)
        self.assertEqual(r.returncode, 0, r.stdout)
        return r.stdout

    def test_guarda_el_fallo_que_llega_despues_del_programa(self):
        self.en_marcha("cerrado")
        self.c.escribe("una hora despues")
        time.sleep(3)
        self.c.archivos["/data/prueba/otro.log"] = f"[game] PPSA01547 ended {IDENTIFICADOR}\n".encode()
        self.c.error("0000004F", "CE-108255-1")
        self.c.cierra_juego()
        self.c.escribe("motivo del fallo: SIGSEGV en el hilo 12")
        for i in range(40):
            self.c.escribe(f"ruido {i}")
        t = self.cierre()
        self.assertIn("CE-108255-1", t)
        self.assertIn("FALLO", t)
        self.assertNotIn("CE-100000-0", t, "ese error es de antes de la prueba")
        r = self.lee("sistema.log")
        for l in ("linea guardada antes de conectar", "[integra] fin", "una hora despues", "motivo del fallo: SIGSEGV en el hilo 12", "ruido 39"):
            self.assertIn(l, r)
        self.assertIn("motivo del fallo", t, "aunque despues haya mucho mas registro")
        self.assertIn("motivo del fallo", self.lee("cierre.log"))
        self.assertIn("ruido 39", self.lee("cierre.log"))
        self.assertNotIn("una hora despues", self.lee("cierre.log"), "solo el trozo del cierre")
        self.assertTrue((self.carpeta / "0000004F.json").exists())
        self.assertIn("ended", self.lee("otro.log"))
        self.assertEqual(len(self.c.enviados), 1)
        self.assertFalse((self.carpeta / "guardia.pid").exists())

    def test_el_error_puede_tardar_mas_que_el_cierre(self):
        self.tiempos["REPOSO"] = 3
        self.en_marcha()
        self.c.cierra_juego()
        self.assertTrue(self.espera(lambda: "se ha cerrado" in self.lee("guardia.txt")))
        time.sleep(0.7)
        self.c.error("0000004F", "CE-108255-1")
        self.c.escribe("ultima linea")
        self.assertIn("CE-108255-1", self.cierre())
        self.assertIn("ultima linea", self.lee("sistema.log"))

    def test_el_fallo_sale_en_el_registro_antes_de_que_el_juego_figure_cerrado(self):
        self.en_marcha()
        self.c.escribe("motivo del fallo")
        time.sleep(0.6)
        self.c.cierra_juego()
        self.cierre()
        self.assertIn("motivo del fallo", self.lee("cierre.log"))

    def test_lo_que_sale_en_cualquier_arranque_no_se_senala(self):
        self.en_marcha()
        self.c.escribe("\tSIGSEGV:       normal")
        for i in range(20):
            self.c.escribe(f"ruido {i}")
        self.c.cierra_juego()
        self.assertNotIn("SIGSEGV", self.cierre())

    def test_cierre_normal(self):
        self.en_marcha()
        self.c.cierra_juego()
        t = self.cierre()
        self.assertIn("sin errores nuevos", t)
        self.assertNotIn("FALLO", t)

    def test_un_error_de_otro_programa_no_es_del_juego(self):
        self.en_marcha()
        self.c.error("0000004F", "CE-108255-1", "NPXS40158")
        self.assertTrue(self.espera(lambda: "NPXS40158" in self.lee("errores.txt")))
        time.sleep(1)
        self.assertNotIn("ha fallado", self.lee("guardia.txt"))
        self.c.cierra_juego()
        t = self.cierre()
        self.assertIn("NPXS40158", t)
        self.assertNotIn("FALLO", t)

    def test_mirar_el_historial_de_errores_no_es_un_fallo(self):
        self.en_marcha()
        self.c.archivos[f"{ERRORES}/00000001.json"] += b"    "  # la consola lo marca como leido y el archivo cambia
        time.sleep(1)
        self.assertEqual(self.lee("cierre.txt"), "")
        self.c.cierra_juego()
        self.assertNotIn("FALLO", self.cierre())

    def test_un_error_a_medio_escribir_se_vuelve_a_leer(self):
        self.en_marcha()
        self.c.error("0000004F", "CE-108255-1")
        entero = self.c.archivos[f"{ERRORES}/0000004F.json"]
        self.c.archivos[f"{ERRORES}/0000004F.json"] = entero[:30]
        time.sleep(1)
        self.assertEqual(self.lee("cierre.txt"), "")
        self.c.archivos[f"{ERRORES}/0000004F.json"] = entero
        t = self.cierre()
        self.assertIn("FALLO", t)
        self.assertNotIn("no se puede leer", t)

    def test_un_error_que_no_se_puede_leer_se_dice(self):
        self.en_marcha()
        self.c.archivos[f"{ERRORES}/0000004F.json"] = b"{roto"
        time.sleep(1)
        self.c.cierra_juego()
        t = self.cierre()
        self.assertIn("no se puede leer 0000004F.json", t)
        self.assertNotIn("sin errores nuevos", t)

    def test_si_falla_y_se_reabre_enseguida_tambien_se_entera(self):
        self.en_marcha()
        self.c.error("0000004F", "CE-108255-1")
        self.assertIn("FALLO", self.cierre())

    def test_un_corte_no_pierde_registro(self):
        self.en_marcha()
        self.c.corta_registro()
        self.c.escribe("durante el corte")
        self.assertTrue(self.espera(lambda: "durante el corte" in self.lee("sistema.log")))
        self.c.escribe("despues del corte")
        self.assertTrue(self.espera(lambda: "despues del corte" in self.lee("sistema.log")))
        self.assertEqual(self.lee("cierre.txt"), "")
        self.assertEqual(self.c.max_lectores, 1)

    def test_una_conexion_atascada_se_renueva(self):
        self.tiempos["CALLADO"] = 2
        self.en_marcha()
        self.c.atasca_registro()
        self.c.escribe("atascada")
        self.assertTrue(self.espera(lambda: "atascada" in self.lee("sistema.log")))

    def test_un_corte_de_red_corto_no_es_un_cierre(self):
        self.tiempos["SIN_RESPUESTA"] = 30
        self.en_marcha()
        self.c.apaga()
        time.sleep(2)
        self.c.encendida = True
        time.sleep(1.5)
        self.assertEqual(self.lee("cierre.txt"), "")
        self.c.escribe("otra vez")
        self.assertTrue(self.espera(lambda: "otra vez" in self.lee("sistema.log")))

    def test_consola_apagada_no_es_juego_cerrado(self):
        self.en_marcha()
        self.c.apaga()
        t = self.cierre()
        self.assertIn("no contesta", t)
        self.assertNotIn("se ha cerrado", t)
        self.assertNotIn("sin errores nuevos", t, "sin consola no se sabe")

    def test_si_el_juego_no_llega_a_abrirse_acaba(self):
        e = self.envia()
        self.assertTrue(self.espera(lambda: self.c.enviados))
        time.sleep(self.tiempos["SIN_ABRIR"] + 3)
        self.assertNotIn("no se ha abierto", self.lee("guardia.txt"), "con el programa en marcha se sigue esperando al juego")
        self.c.fin_programa.set()
        e.communicate(timeout=20)
        self.assertIn("no se ha abierto", self.cierre())

    def test_sin_registro_no_se_envia(self):
        self.c.registro_mudo = True
        e = self.envia()
        t, _ = e.communicate(timeout=30)
        self.assertEqual(e.returncode, 1)
        self.assertIn("no se ha enviado nada", t)
        self.assertEqual(self.c.enviados, [])
        self.assertFalse(self.carpeta.exists(), "asi se puede volver a intentar con el mismo nombre")

    def test_sin_lista_de_errores_no_se_envia(self):
        self.c.archivos = {k: v for k, v in self.c.archivos.items() if "error" not in k}
        self.c.carpetas = {"/mnt/sandbox"}
        e = self.envia()
        t, _ = e.communicate(timeout=30)
        self.assertEqual((e.returncode, self.c.enviados), (1, []), t)

    def test_el_ensayo_y_el_estado_no_vacian_el_registro(self):
        r = self.orden("enviar", "--elf", self.elf, "--suma", self.suma, "--carpeta", self.carpeta, "--juego", "cerrado", "--ensayo")
        self.assertEqual(r.returncode, 0, r.stdout)
        self.orden("estado")
        self.assertEqual(self.c.conexiones_registro, 0)
        self.assertEqual(self.c.enviados, [])
        self.assertFalse(self.carpeta.exists())

    def test_dos_vigilancias_a_la_vez_no(self):
        self.en_marcha()
        r = self.orden("guardia", "--carpeta", self.carpeta)
        self.assertEqual(r.returncode, 1)
        self.assertEqual(self.c.max_lectores, 1)

    def test_una_vigilancia_cortada_se_puede_retomar(self):
        self.en_marcha()
        pid = self.carpeta / "guardia.pid"
        subprocess.run(["kill", pid.read_text().strip()])
        self.assertTrue(self.espera(lambda: not pid.exists()))
        self.assertTrue(self.espera(lambda: self.c.vivos() == 0), "no deja ninguna conexion suelta")
        self.c.escribe("entre medias")
        g = subprocess.Popen(["bash", str(GUION), "guardia", "--config", self.config(), "--carpeta", str(self.carpeta)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.assertTrue(self.espera(lambda: "entre medias" in self.lee("sistema.log")))
        self.assertIn("linea guardada antes de conectar", self.lee("sistema.log"))
        self.c.error("0000004F", "CE-108255-1")
        self.assertIn("FALLO", self.cierre())
        g.wait(10)

    def test_si_matan_la_vigilancia_de_golpe_se_retoma_sin_dos_lectores(self):
        self.en_marcha()
        subprocess.run(["kill", "-9", (self.carpeta / "guardia.pid").read_text().strip()])
        time.sleep(0.5)
        g = subprocess.Popen(["bash", str(GUION), "guardia", "--config", self.config(), "--carpeta", str(self.carpeta)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.assertTrue(self.espera(lambda: self.c.conexiones_registro == 2))
        self.assertEqual((self.c.vivos(), self.c.max_lectores), (1, 1))
        self.c.escribe("retomada")
        self.c.error("0000004F", "CE-108255-1")
        self.assertIn("FALLO", self.cierre())
        self.assertIn("retomada", self.lee("sistema.log"))
        g.wait(10)

    def test_si_matan_la_vigilancia_y_la_consola_se_va_no_queda_nada(self):
        self.en_marcha()
        subprocess.run(["kill", "-9", (self.carpeta / "guardia.pid").read_text().strip()])
        (self.carpeta / "guardia.pid").unlink()
        self.c.apaga()  # tearDown comprueba que no quedan procesos sueltos

    def test_no_escribe_en_la_consola_y_tacha(self):
        self.en_marcha()
        self.c.archivos["/data/prueba/otro.log"] = f"cuenta {IDENTIFICADOR}\n".encode()
        self.c.escribe(f"usuario {IDENTIFICADOR} fin")
        self.c.error("0000004F", "CE-108255-1")
        self.cierre()
        self.assertEqual({o for o, _ in self.c.ordenes} - {"USER", "PASS", "PWD", "CWD", "EPSV", "TYPE", "LIST", "RETR", "SIZE", "QUIT"}, set())
        for f in self.carpeta.iterdir():
            self.assertNotIn(IDENTIFICADOR, f.read_text(errors="replace"), f.name)
        self.assertIn("usuario XXXXXXXX fin", self.lee("sistema.log"))

if __name__ == "__main__":
    unittest.main()
