# CyberLens Pro (VST3 - Windows 64-bit / REAPER)

Plugin dinamico de desenmascaramiento espectral y Master Hub con comunicacion entre pistas, boton **DELTA**, instrumentos ampliados (*Strings/Cuerdas*, *Winds/Vientos*, *Keys/Teclados*), limpieza automatica de instancias y recomendacion global de EQ al finalizar la reproduccion.

## Compilacion automatica en GitHub Actions

1. Descomprime `CYBERLENS_PRO_PROYECTO.zip`.
2. Crea un repositorio nuevo en GitHub (por ejemplo `CyberLens-Pro-Clean`).
3. En Windows activa **Ver -> Mostrar -> Elementos ocultos** para incluir la carpeta `.github`, y sube todo el contenido que esta dentro de `CYBERLENS_PRO/` a la raiz del repositorio.
4. Ve a la pestana **Actions** y espera a que termine con palomita verde.
5. Descarga el Artifact **`CyberLensPro-VST3-Windows-x64`**, descomprimelo y copia **`CyberLens Pro.vst3`** en:
   `C:\Program Files\Common Files\VST3\`
6. Abre **REAPER** y haz **Re-scan** en `Options -> Preferences -> Plug-ins -> VST`.
