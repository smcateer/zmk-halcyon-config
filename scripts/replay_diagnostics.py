"""Generate repeated boundary and USB capacity checks for the replay image."""


def boundaries(repeats):
    for n in range(repeats):
        for term, keys in (
            (280, [(hand+"M"+str(i), "KEY_"+letter, "KEY_LEFT"+mod)
                   for hand, letters in (("L", "RSTH"), ("R", "OIAN"))
                   for i, (letter, mod) in enumerate(zip(letters, ("META","ALT","CTRL","SHIFT")), 1)]),
            (250, [("LT5","KEY_B",None), ("RT4","KEY_L",None)]),
        ):
            for delta in (-1,0,1):
                rows, expected = [], []
                for j,(key,tap,hold) in enumerate(keys):
                    # Separate releases and the following press by >500 ms.
                    start = 900*j
                    rows.extend([[start,"down",key],[start+term+delta,"up",key]])
                    output = tap if delta<0 else hold
                    if output:
                        expected.extend([["down",output],["up",output]])
                yield dict(name=f"Boundary {term+delta} ms round {n+1}",
                           inputs=rows,expected=expected)


def capacity():
    # Change only the number of extra keyboard reports on the 1 kHz plateau.
    for rate, taps in ((500,10),(950,10),(980,10),(1000,0),(1000,5),(1000,10)):
        rows = [[i*1000//rate,"move",1,0] for i in range(rate)]
        for i in range(taps):
            start = 50 + i*1000//taps
            rows.extend([[start,"down","LT1"],[start+25,"up","LT1"]])
        rows.sort(key=lambda r:r[0])
        yield dict(name=f"USB {rate} Hz + {2*taps} key reports",
                   inputs=rows,expected=[r[1:] if r[1]=="move" else [r[1],"KEY_V"] for r in rows])


def generate(rounds=5, only=None):
    """Build the timing suite, or one of its focused subsets."""
    if not 1 <= rounds <= 100 or only not in (None, "boundaries", "usb"):
        raise ValueError("Use 1–100 rounds and a recognised diagnostic subset")
    cases = []
    if only != "usb":
        cases.extend(boundaries(rounds))
    if only != "boundaries":
        cases.extend(capacity())
    return {"type": only or "timing", "cases": cases}


if __name__ == "__main__":
    raise SystemExit("Run tests through scripts/input_gaps.py --timing, --boundaries or --usb")
