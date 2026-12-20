# File CAD delle valvole

Questa cartella contiene il modello 3D delle valvole a farfalla (vedi [docs/valvola.md](../docs/valvola.md)).

```
cad/
  valvola-farfalla.FCStd    modello FreeCAD (modificabile)
  stl/                      parti pronte per la stampa 3D
```

## Da fare prima di pubblicare (per chi ha il modello originale)

1. Apri il file in FreeCAD.
2. Se contiene il modello di un servo SG90 scaricato da internet (oggetto `2051_servo_tower-pro-sg90.pk2`), **eliminalo** e salva con un altro nome: serve solo a posizionare il servo, e non si sa con quale licenza è stato distribuito.
3. Esporta le parti da stampare: seleziona le parti, poi *File → Esporta → Mesh Formats (*.stl)*, e salva gli STL nella cartella `stl/`.

Licenza dei file di questa cartella: CC BY-SA 4.0 (vedi `LICENSE-DOCS.md`).
