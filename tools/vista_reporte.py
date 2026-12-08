"""Llena una plantilla de Excel con datos de ejemplo y la convierte a imagen, para ver cómo
queda el reporte impreso sin Windows ni Excel.

Uso:  pruebas --documento compras | python tools/vista_reporte.py salida.png
      (tipos: compras, ventas, cierre, deudas, cuenta, caja, general)

Hace lo mismo que win/Excel.cpp: escribe cada celda con nombre y pega cada tabla a partir
de su celda de inicio (con formato de número y bordes). Necesita LibreOffice (soffice) y
pdftoppm. La marca de agua no se pone. Las letras pueden verse un poco distintas a Excel.
"""
import datetime
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import openpyxl
from openpyxl.styles import Border, Side

RAIZ = Path(__file__).resolve().parent.parent


def valor(v):
    if isinstance(v, dict) and "fecha" in v:
        return datetime.datetime.strptime(v["fecha"], "%Y-%m-%d")
    return v


def celda_de(libro, nombre):
    """Hoja y coordenada de la celda con nombre (o None si la plantilla no la tiene)."""
    dn = libro.defined_names.get(nombre)
    if dn is None:
        for hoja in libro.worksheets:
            if nombre in hoja.defined_names:
                dn = hoja.defined_names[nombre]
                break
    if dn is None:
        return None
    for titulo, ref in dn.destinations:
        return libro[titulo], ref.replace("$", "").split(":")[0]
    return None


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    salida = Path(sys.argv[1]).resolve()
    doc = json.load(sys.stdin)
    libro = openpyxl.load_workbook(RAIZ / "plantillas" / doc["plantilla"])
    for nombre, v in doc["celdas"].items():
        destino = celda_de(libro, nombre)
        if destino:
            hoja, ref = destino
            hoja[ref].value = valor(v)
    fino = Side(style="thin", color="000000")
    borde = Border(left=fino, right=fino, top=fino, bottom=fino)
    for tabla in doc["tablas"]:
        destino = celda_de(libro, tabla["nombre"])
        if not destino or not tabla["filas"]:
            continue
        hoja, ref = destino
        inicio = hoja[ref]
        for i, fila in enumerate(tabla["filas"]):
            for j, v in enumerate(fila):
                c = hoja.cell(row=inicio.row + i, column=inicio.column + j)
                c.value = valor(v)
                c.number_format = tabla["formatos"][j]
                c.border = borde
    with tempfile.TemporaryDirectory() as tmp:
        xlsx = Path(tmp) / "reporte.xlsx"
        libro.save(xlsx)
        subprocess.run(["soffice", "--headless", "--convert-to", "pdf", "--outdir", tmp, str(xlsx)],
                       check=True, capture_output=True)
        base = Path(tmp) / "pagina"
        subprocess.run(["pdftoppm", "-png", "-r", "110", "-f", "1", "-l", "1", str(Path(tmp) / "reporte.pdf"),
                        str(base)], check=True)
        png = sorted(Path(tmp).glob("pagina*.png"))[0]
        shutil.copy(png, salida)
    return 0


if __name__ == "__main__":
    sys.exit(main())
