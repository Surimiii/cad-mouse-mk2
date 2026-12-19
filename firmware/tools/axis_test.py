"""Guided axis test for the CAD Mouse MK2.

Requires firmware built with Config::ENABLE_AXIS_DIAG = true.
Run with the PlatformIO Python (it ships pyserial):

    C:\\Users\\<you>\\.platformio\\penv\\Scripts\\python.exe firmware/tools/axis_test.py COM6

For each gesture: hold the knob in position, press Enter, keep holding
~2 s until the next prompt. Results are printed and saved to axis_test_log.txt.
"""

import statistics
import sys
import time

import serial

AXES = ["Tx", "Ty", "Tz", "Rx", "Ry", "Rz"]
CHANNELS = [f"M{m}{c}" for m in (1, 2, 3) for c in "xyz"]

# (key, French prompt, pair id). Each pair should hit the same axis with
# opposite signs.
GESTURES = [
    ("repos", "Ne touche PAS la souris", None),
    ("droite", "POUSSE le bouton vers la DROITE (sans l'incliner)", "T-lat"),
    ("gauche", "POUSSE le bouton vers la GAUCHE", "T-lat"),
    ("avant", "POUSSE le bouton vers l'AVANT (loin de toi, sans l'incliner)", "T-av"),
    ("arriere", "TIRE le bouton vers l'ARRIERE (vers toi)", "T-av"),
    ("haut", "SOULEVE le bouton vers le HAUT", "T-vert"),
    ("bas", "APPUIE le bouton vers le BAS", "T-vert"),
    ("incl_avant", "INCLINE le bouton vers l'AVANT (le haut part loin de toi)", "R-av"),
    ("incl_arriere", "INCLINE le bouton vers l'ARRIERE (vers toi)", "R-av"),
    ("incl_droite", "INCLINE le bouton vers la DROITE", "R-lat"),
    ("incl_gauche", "INCLINE le bouton vers la GAUCHE", "R-lat"),
    ("tourne_h", "TOURNE le bouton dans le sens des AIGUILLES d'une montre "
     "(pince-le par les côtés, sans l'incliner ni appuyer)", "R-tour"),
    ("tourne_ah", "TOURNE le bouton dans le sens INVERSE des aiguilles "
     "(même prise, sans l'incliner)", "R-tour"),
]

CAPTURE_S = 1.5


def read_frames(ser, seconds):
    frames = []
    end = time.time() + seconds
    while time.time() < end:
        line = ser.readline().decode(errors="ignore").strip()
        if not line.startswith("D,"):
            continue
        parts = line.split(",")[1:]
        if len(parts) != 21:
            continue
        try:
            frames.append([float(p) for p in parts])
        except ValueError:
            pass
    return frames


def mean_cols(frames):
    return [statistics.fmean(col) for col in zip(*frames)]


def fmt_row(label, values, width=7, prec=1):
    return f"{label:<13}" + "".join(f"{v:>{width}.{prec}f}" for v in values)


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM6"
    # Optional: "tourne" (or any prefix) to test only some gestures, e.g.
    #   axis_test.py COM6 tourne
    if len(sys.argv) > 2:
        keep = sys.argv[2]
        GESTURES[:] = [g for g in GESTURES if g[0] == "repos" or g[0].startswith(keep)]
    out = []

    def log(msg=""):
        print(msg)
        out.append(msg)

    try:
        ser = serial.Serial(port, 115200, timeout=0.2)
    except serial.SerialException as e:
        print(f"Impossible d'ouvrir {port}: {e}")
        print("Ferme tout moniteur série (PlatformIO, Teleplot...) et réessaie.")
        return 1

    ser.reset_input_buffer()
    if not read_frames(ser, 1.5):
        print("Aucune donnée 'D,...' reçue.")
        print("- Le firmware est-il compilé avec ENABLE_AXIS_DIAG = true ?")
        print("- L'anneau est-il VERT (état Idle) ? Sinon attends la fin de la calibration.")
        return 1

    print("\nTest des axes. Pour chaque geste : mets le bouton en position,")
    print("appuie sur Entrée, et MAINTIENS jusqu'au geste suivant.")
    print("Mouvement franc mais pas jusqu'à la butée.\n")

    results = {}
    for key, prompt, _ in GESTURES:
        input(f">> {prompt}, puis Entrée... ")
        ser.reset_input_buffer()
        time.sleep(0.3)  # let the filter settle
        ser.reset_input_buffer()
        frames = read_frames(ser, CAPTURE_S)
        if not frames:
            print("   pas de données, on recommence ce geste")
            frames = read_frames(ser, CAPTURE_S)
        results[key] = mean_cols(frames) if frames else [0.0] * 21
        sent = results[key][15:21]
        dom = max(range(6), key=lambda i: abs(sent[i]))
        print(f"   -> axe dominant envoyé : {AXES[dom]} = {sent[dom]:+.0f}")

    ser.close()

    log("\n=== Deltas capteurs (mT, moyenne) ===")
    log(fmt_row("geste", [], 0) + "".join(f"{c:>7}" for c in CHANNELS))
    for key, _, _ in GESTURES:
        log(fmt_row(key, results[key][0:9], prec=2))

    log("\n=== Axes AVANT filtre / zone morte ===")
    log(f"{'geste':<13}" + "".join(f"{a:>7}" for a in AXES))
    for key, _, _ in GESTURES:
        log(fmt_row(key, results[key][9:15]))

    log("\n=== Axes ENVOYÉS au PC (±350) ===")
    log(f"{'geste':<13}" + "".join(f"{a:>7}" for a in AXES))
    for key, _, _ in GESTURES:
        log(fmt_row(key, results[key][15:21]))

    log("\n=== Analyse par paire (sur les axes avant filtre) ===")
    pairs = {}
    for key, _, pair in GESTURES:
        if pair:
            pairs.setdefault(pair, []).append(key)
    expected = {"T-lat": 0, "T-av": 1, "T-vert": 2, "R-av": 3, "R-lat": 4, "R-tour": 5}
    for pair, (a, b) in pairs.items():
        va, vb = results[a][9:15], results[b][9:15]
        da = max(range(6), key=lambda i: abs(va[i]))
        db = max(range(6), key=lambda i: abs(vb[i]))
        status = "OK"
        if da != db:
            status = "PROBLÈME : axes différents"
        elif da != expected[pair]:
            status = f"PROBLÈME : attendu {AXES[expected[pair]]}"
        elif va[da] * vb[db] > 0:
            status = "PROBLÈME : même signe dans les deux sens"
        log(f"{a:>12} -> {AXES[da]} {va[da]:+7.0f} | {b:<12} -> {AXES[db]} {vb[db]:+7.0f}  {status}")

    with open("axis_test_log.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    print("\nRésultats enregistrés dans axis_test_log.txt")
    return 0


if __name__ == "__main__":
    sys.exit(main())
