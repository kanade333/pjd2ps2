# PrimaPort (c) 2026 the PrimaPort authors; license GPL-3.0-or-later, with the additional permission in licenses/PrimaPort.txt
"""The lists of the level editor of extend, read on the screen of the real game: their order, their names (translated in simple words) and what each thing takes of the 6000 of a creation.
Our numbers stay those of the files (edition.py): the sheets of wii/perso and the saved creations hold them. ORDRE: these numbers, in the order of the game."""
import re
def couper(t):                              # « Walk 1..3 » is three names
    r = []
    for x in (x.strip() for l in t.splitlines() for x in l.split("|")):
        q = re.fullmatch(r"(.*?)(\d+)\.\.(\d+)", x); r += [f"{q[1]}{i}" for i in range(int(q[2]), int(q[3]) + 1)] if q else [x]
    return r
def nombres(t): return [int(x) for x in t.split()]
# the motions: the 72 of the first game (the names of their files, mca00_50_23...), then all the others as their files go
D1 = """50_23 70_13 50_20 50_21 50_22 50_28 50_18_B 70_14 50_19 50_10 50_12 50_13 50_14 50_17 50_24 50_31 50_49 50_51 50_25 50_26_A 50_26_B 50_27 50_29 50_32 50_50 50_55 50_30 50_33 50_34 50_35 50_36 50_57 50_58 50_59 50_52 50_53 50_54
50_37 50_38 50_39 50_40 50_41 50_42 50_43 50_60_A 50_60_B 50_60_C 70_22 50_56_A 50_56_B 70_11 70_12 70_15 70_16 70_17 70_18 50_46 50_47 50_48 70_19 70_23 70_24 70_25 70_28 70_29 70_30 70_20 70_21 70_26 70_27 70_31 70_32""".split()
D = """Normal walk 1..2|Haughty walk|Rhythm walk|Lively walk|Sexy walk|Normal run 1..2|Airplane run|This way|What do I do?|Wave (right)|Wave (left)|Conductor|Skip|Air crawl|Go go|Stepping jump|Bunny ear dance|Creative dance|Creative dance, turned|Cossack dance
Knee bend dance|Wiggle dance|Jumping dance|Tap dance|Hip swing rhythm|Hula dance|Lively dance 1..3|Monkey dance 1..3|Para Para 1..3|One-two step 1..7|Idol step 1..3|One arm up, spin CCW|Both arms up, spin CW|Both arms up, spin CCW|Greeting 1..2|Ballad 1..2
Rhythm 1..2|Upper body loop 1..3|Loop motion 1..2|With a mic 1..2|Ballet 1..3|Long dance 1..6|Male idol dance 1..5|Break dance 1..6|Disco dance|Top star dance|Techno Para 1..3|Cheer squad 1..2|Exercise 1..3|Straight punch|Original dance|Male walk 1..3
Macho pose 1..2|Flamenco 1..6|Awa dance 1..2|Bon dance 1..2|Comedy dance|Haka|Final pose 1..5|Acting 1..5|Swing a stick|Spin a stick|With a mic 3..4|With a fan 1..2|Fierce conducting|Diagonal slash|Side slash|Nod 1..5|Bow 1..5|Joy 1..2|Anger 1..2|Sadness 1..2
Fun|Surprise|Laugh|Trouble|On the phone|Present|Refusal|Action 1..3|Idol dance 1..3|Saying no 1..3|Pushed (lengthwise)|Pushed (sideways)|Moving while singing|Waiting 1..3|Sitting 1..6|Robot dance 1..3|Oklahoma Mixer (right)|Oklahoma Mixer (left)
Spin dance 1 (front)|Spin dance 1 (back)|Spin dance 2 (front)|Spin dance 2 (back)|Big greeting 1 (female)|Big greeting 2 (female)|Big greeting 3 (female)|Big greeting 1 (male)|Big greeting 2 (male)|Big greeting 3 (male)|Sit on the ground|Stage greeting (right)|Stage greeting (left)"""
F = """Nature stage|Classroom|Church|Highway|Highway 2|Riverbank at sunset|Poolside|School rooftop|Riverbank by day|Near-future town|Seashore|Live stage|Live venue|Street stage|Keyboard stage|Grassland|Flower field|Desert|Flat land|Star stage
Live house, blue light|Live house, white light|Live house, red light|Giant field|Lone tree hill|Room with a sofa|Hall|Hall 2|Pink room|Colony stairs|Moon ruins|Space|Open-air concert hall|Corner on the hill|City street|Pampas grass field|Forest ruins|Station platform|Candy shop
Park (stairs)|Park (hilltop)|Lemongrass|School festival stage|Cyberspace|Clock tower|Japanese stage|Tatami parlour|Abandoned railway|Spaceship cockpit|Sky observatory|Little house (night)|Little house (day)|Inside the house|Street live stage|Vegetable stage
Temple in the sky|Ruins|Church (ruins)|First-aid kit stage|Town crossing|Underground stage|Control room|Butterfly stage|Satellite stage|Throne|Heart stage|Screen stage|Music room|Karakuri bridge|Water stage|School street (spring)|School street (winter)|Festival grounds
Sports day|White room|Grand piano in the sky|Sleeping instruments|Beach|Garden|Live stage 2|Street stage (winter)|Dome live stage 1|Fantasy highway|Electric stage|Japanese stage (sakura)|Jazz stage|Dome live stage 2|Laser stage|Theatre (before)|Inside a train|Theatre
Love stage (front)|Love stage (back)|Control room 2|Space station|Plain|Town (ruins)|Wire fence stage 1..2|Fountain park|White greenhouse|Coloured greenhouse|Tall clock tower|Wilds with a monument|Crumbled ruins|Cabaret stage|Back alley|Torii stage|Tatami room
Inside the school|Wrecked library|Hill under the sky|Window room (evening)|Window room (night)|Stars and frost|Outer space|Birdcage|Palace|Japanese garden|Cat park|Clear sky stage|Giant traffic light|Background (white)|Background (black)"""
O = """Microphone|Leek|Frozen tuna|Ice cream|Cane|Umbrella|Magic wand|Candy|Round fan|Paintbrush|Frying pan|Ladle|Winged mic|Glow stick|Baton|Bouquet|Hand bell|Tambourine|Paper slapper|Folding fan|PV mic A|PV mic B|PV mic C|PV mic D|PV mic E|PV mic F|PV mic G
Plastic bottle|Drink carton|Mobile phone|Light sword|Tuna bones|Big ice cream|Ice cream spoon"""
E = """Cherry blossoms|Rain|Snow|Thunder|Flames|Feathers|Fireworks|Hearts|Sparkles|Lens flare (right)|Lens flare (left)|Light rays (right)|Light rays (left)|Focus lines|Speed lines (right)|Speed lines (left)|Speed lines (up)|Speed lines (down)
Fade out (white)|Fade in (white)|Fade out (black)|Fade in (black)|Fade out (right-left)|Fade out (left-right)|Fade out (top-bottom)|Fade out (bottom-top)|Autumn leaves|Screen filter 1..5|Light orbs 1..2|Petals|Lightning"""
M = ["Endless Nightmare", "Cardioid", "EXtend", "Hometown", "Nande?", "Hallo World", "I'm Crazy For You", "Neko na Kimi", "Toki ni Soft, Toki ni Dark", "Start of Rainbow -first step-", "Aiiro no Hi -second flight-", "Koi no Inori -extend your wave-"]     # the names a creation gets
M_JEU = ["Endless Nightmare", "Cardioid", "EXtend", "Hometown", "なんで？", "Hallo World", "I'm Crazy For You", "猫なキミ", "時にはsoftに、時にはdarkに", "Start of Rainbow ～first step～", "藍色の日、空翔ける ～second flight～", "恋の祈り ～extend your wave～"]   # read in the lists of the editors of 2nd and extend, each one heard there
B = """Button sound 1..11|Hi-hat 1..3|Cymbal|Snare 1..2|Tom-tom 1..3|Kick drum 1..2|Bass drum|Big drum|Wood block 1..2|Stick|Tambourine|Cowbell|Bell 1..2|Clap|Sonar 1..2
Aha (Miku)|Yo (Miku)|Fuu (Miku)|Yay (Miku)|Woof (Rin)|YO! (Rin)|YO! (Len)|HEY! (Len)"""
O_B = [*range(6), *range(39, 44), *range(7, 27), *range(28, 39)]                       # the numbers of their files, from 0, heard one after the other in the game: 7 and 28 are not in its list
O_F = nombres("""0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 23 24 21 22 25 26 28 27 29 30 31 32 33 34 35 75 36 37 38 76 39 40 41 42 44 45 46 47 48 51 52 58 53 54 55 56 57 59 60 61 62 63 64 65 66 67 68 69 70 71 82 80 81 72 73 74 77 83 84 85 86 87 88 89
90 91 92 93 94 95 96 97 98 99 100 101 102 103 104 105 106 107 108 109 110 111 112 113 114 115 116 117 118 119 120 121 122 123 124 125 126 159 160""") + list(range(127, 159))
COUTS = {g: nombres(t) for g, t in {"d": """30 26 34 40 38 34 25 24 24 21 59 61 55 44 34 32 22 49 25 21 21 42 58 55 93 59 91 145 60 55 62 61 114 64 58 76 56 40 43 44 42 59 72 41 35 33 48 30 31 31 101 72 124 129 28 43 38 104 65 68 93 70 39 121 147 176 124 118 113
114 140 131 46 33 77 81 91 58 35 54 98 88 97 87 87 134 152 228 71 103 67 125 105 45 141 35 39 37 147 143 72 117 41 166 113 168 39 39 134 243 31 101 35 41 135 136 76 53 48 36 66 54 35 26 29 45 166 39 61 74 101 67 69 74 77
82 57 73 61 69 100 170 109 103 170 145 318 56 144 184 251 339 220 143 238 237 201 249 182 195 124 145 182 126 113 395 208 247 267 69 51 41 52 36 51 228 111 185 256 256 53 51 54 51 156 177 208 167 180 175 277 101 91""", "o": """54 54 47 47 99 92 92 85 85 45 45 88 88 84 84 29 29 77 77 76 76 104 104 90 90 82 82 45 45 28 28 90 90 87 87 59 59 33 33 59 59 108 108 97 97 82 82 106 106 115 115 81 81 84 84 80 80 81 81 73 78 141 142 97 87 74 80 81 81""",
"f": """479 772 433 599 348 685 1072 755 554 465 798 600 521 458 522 161 285 577 603 705 844 807 883 1001 558 588 453 691 559 691 1059 460 516 1197 1004 662 622 874 945 491 410 443 593 190 2077 525 394 1112 266 600 332 450 323
1145 1087 872 569 344 800 713 792 898 995 908 1558 604 2193 2636 652 1508 409 335 310 503 501 885 590 887 617 885 525 1766 615 912 717 760 957 776 478 989 634 284 214 898 435 279 428 735 892 1149 1085 1252 967 1185 621
1073 611 675 849 737 653 908 370 419 187 887 1607 974 572 1060 934 1160 129 129 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260 260""", "e": """94 22 44 24 48 99 91 40 28 23 21 15 17 13 10 10 10 10 6 6 6 6 4 4 4 4 54 96 97 95 95 14 202 39 58 196"""}.items()}      # each in the order of its list
def listes(danses):                         # danses: the names of their files -> {kind: (order, names in this order)}
    ou = {re.match(r"mca00_(.*)_body", f)[1]: i for i, f in enumerate(danses) if f.startswith("mca00_")}; o = [ou[x] for x in D1]; o += [i for i in range(len(danses)) if i not in o]
    mains = [(2 * i + k, f"{x} ({'right' if k else 'left'})") for i, x in enumerate(couper(O)) for k in (1, 0)]; mains.insert(4, (68, "Leek (both hands)"))
    r = {"d": (o, couper(D)), "o": tuple(map(list, zip(*mains))), "f": (O_F, couper(F) + [f"Illustration {i:03d}" for i in range(1, 33)]), "e": (list(range(36)), couper(E))}
    for g, (a, b) in r.items(): assert len(a) == len(set(a)) == len(b) and all(len(x) < 24 for x in b), (g, len(a), len(set(a)), len(b), [x for x in b if len(x) > 23])
    return r
if __name__ == "__main__":
    import edition, os
    L = edition.liste(); r = listes([os.path.basename(q[2]) for q in L if q[0] == "d"]); print({g: len(a) for g, (a, b) in r.items()}, len(couper(B)), {g: len(COUTS[g]) for g in r}); assert all(len(COUTS[g]) == len(r[g][0]) for g in r) and len(couper(B)) == len(set(O_B)) == len(O_B)
