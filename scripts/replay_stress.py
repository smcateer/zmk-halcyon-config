"""Build deterministic longer replay tests on demand."""
import itertools
import random


def generate():
    cases = []

    def add(name, inputs, expected):
        cases.append(dict(name=name, inputs=inputs, expected=expected))

    def tap(key):
        return [["down", key], ["up", key]]

    for hand, letters in (("L", "RSTH"), ("R", "OIAN")):
        for i, (letter, modifier) in enumerate(zip(letters, ("META", "ALT", "CTRL", "SHIFT")), 1):
            p = f"{hand}M{i}"
            for duration in (279, 280, 281):
                key = letter if duration < 280 else "LEFT"+modifier
                add(f"{p} held {duration} ms", [[0,"down",p],[duration,"up",p]], tap("KEY_"+key))

    for p, letter in (("LT5","B"), ("RT4","L")):
        for duration in (249,250,251):
            add(f"{p} held {duration} ms", [[0,"down",p],[duration,"up",p]],
                tap("KEY_"+letter) if duration < 250 else [])

    for gap in (-10, 10):
        events = [[0,"down","LT5"],[150,"up","LT5"],[150+gap,"turn","left",1]]
        expected = ([["down","KEY_LEFTALT"], *tap("KEY_TAB"), ["up","KEY_LEFTALT"]] if gap<0
                    else [*tap("KEY_B"),["down","KEY_LEFTCTRL"],["down","KEY_LEFTMETA"],
                          *tap("KEY_RIGHT"),["up","KEY_LEFTCTRL"],["up","KEY_LEFTMETA"]])
        add(f"Detent {gap:+} ms from LT5 release", sorted(events), expected)

    # All press and release permutations for three independently addressable buttons.
    for presses in itertools.permutations(["M4","M5","M6"]):
        for releases in itertools.permutations(presses):
            events, expected = [], []
            for i,p in enumerate(presses+releases):
                op = "down" if i<3 else "up"
                events.append([30*i,op,p])
                if p=="M5":
                    if op=="up":
                        expected.extend(tap("BTN_MIDDLE"))
                else:
                    expected.append([op,"BTN_RIGHT" if p=="M4" else "BTN_LEFT"])
            add(f"Overlap {presses} then {releases}", events, expected)

    for rate in (125,500,1000):
        events = [[t,"move",1,0] for t in range(0,1000,1000//rate)]
        for t in range(50,1000,100):
            events.extend([[t,"down","LT1"],[t+25,"up","LT1"]])
        events.sort(key=lambda row: row[0])
        add(f"{rate} Hz plus typing",events,
            [e[1:] if e[1]=="move" else [e[1],"KEY_V"] for e in events])

    rng = random.Random(41)
    events, expected = [], []
    for i in range(400):
        p,key=rng.choice([("LT1","KEY_V"),("LT2","KEY_W"),("M4","BTN_RIGHT"),("M6","BTN_LEFT")])
        events.extend([[10*i,"down",p],[10*i+5,"up",p]])
        expected.extend(tap(key))
    add("Seed 41 mixed burst",events,expected)

    for block in range(10):
        events, expected = [], []
        for i in range(200):
            t=60*i
            events.extend([[t,"down","LL4"],[t+10,"up","LL4"],[t+20,"down","RM4"],[t+35,"up","RM4"]])
            expected.extend(tap("KEY_LEFT"))
        add(f"200 NAV excursions, block {block+1}",events,expected)

    return {"type": "stress", "cases": cases}


if __name__ == "__main__":
    raise SystemExit("Run tests through scripts/input_gaps.py --stress")
