"""Mete errores a proposito en una copia del codigo, uno cada vez, y comprueba que las pruebas los detectan.
   errores_a_proposito.py <errores.json> [procesos]
Cada error: {"nombre", "archivo", "antes", "despues"}. "orden" compila y pasa la prueba dentro de la copia ({d})."""
import concurrent.futures as cf, json, pathlib, shutil, subprocess, sys, tempfile

def prueba(caso, orden, archivos, raiz):
    with tempfile.TemporaryDirectory() as d:
        for a in archivos:
            origen = raiz / a
            destino = pathlib.Path(d) / a
            destino.parent.mkdir(parents=True, exist_ok=True)
            shutil.copytree(origen, destino) if origen.is_dir() else shutil.copy(origen, destino)
        f = pathlib.Path(d) / caso["archivo"]
        t = f.read_text()
        if t.count(caso["antes"]) != 1:
            return caso["nombre"], f"NO APLICADO (aparece {t.count(caso['antes'])} veces)"
        f.write_text(t.replace(caso["antes"], caso["despues"]))
        try:
            r = subprocess.run(orden.format(d=d, raiz=raiz), shell=True, cwd=d, capture_output=True, text=True, timeout=240)
        except subprocess.TimeoutExpired:
            return caso["nombre"], "detectado (no termina)"
        if r.returncode == 0:
            return caso["nombre"], "NO DETECTADO"
        if "error:" in r.stderr and "runtime error" not in r.stderr:
            return caso["nombre"], "NO COMPILA: " + r.stderr.split("error:")[1][:90]
        return caso["nombre"], "detectado"

def main():
    e = json.loads(pathlib.Path(sys.argv[1]).read_text())
    raiz = pathlib.Path(__file__).resolve().parent.parent
    # sin ningun error tiene que pasar: si no, todo pareceria detectado
    f = pathlib.Path(raiz / e["errores"][0]["archivo"]).read_text()
    nada = {"nombre": "sin errores", "archivo": e["errores"][0]["archivo"], "antes": f, "despues": f}
    if prueba(nada, e["orden"], e["archivos"], raiz)[1] != "NO DETECTADO":
        print("la prueba falla sin meter ningun error: no se puede decir nada")
        return 2
    with cf.ThreadPoolExecutor(int(sys.argv[2]) if len(sys.argv) > 2 else 3) as p:
        res = list(p.map(lambda c: prueba(c, e["orden"], e["archivos"], raiz), e["errores"]))
    for n, r in res:
        print(f"{r}: {n}")
    bien = sum(r.startswith("detectado") for _, r in res)
    print(f"{bien} de {len(res)} detectados")
    return bien != len(res)

sys.exit(main())
