"""Generates src/ObjectTable.inc from the in-game object dump (tools/objects-2.2091.tsv).

Every id below is looked up in the dump. The script fails when an id does not exist or when
the game itself does not classify it as a non-solid decoration object (GameObjectType 7).
Style letters: M Modern, G Glow, I Minimal, T Tech, N Neon, H Hell, F Fire, C Ice, S Space,
A Nature, Y Cyberpunk, D Industrial, Q Aqua, K Candy, W Halloween, X Christmas, E Desert, L NULL, P Nullscapes,
R Nine Circles, V Final Fantasy, * all.
"""
import csv, pathlib
here = pathlib.Path(__file__).parent
dump = {int(r["id"]): r for r in csv.DictReader(open(here / "objects-2.2091.tsv", encoding="utf8"), delimiter="\t")}
ORDER = "MGITNHFCSAYDQKWXELPRV"
# ids, category, styles, base role, detail role, scale min, max, rotation min, max
SPEC = [
 # building blocks of the generator
 ("211", "Block", "*", "Fill", "None", .02, 60, 0, 360),
 ("693 694", "Slope", "*", "Fill", "None", 1, 1, 0, 360),
 ("503 504 1011", "Gradient", "*", "Glow", "None", .2, 60, 0, 360),
 ("1886 1887 1888", "Orb", "*", "Glow", "None", .4, 3, 0, 0),
 # textures on top of a structure, exactly one grid cell
 ("1820", "Tile", "MTNYI", "Tile", "None", 1, 1, 0, 0),
 ("259", "Tile", "MCG", "Tile", "None", 1, 1, 0, 0),
 ("266", "Tile", "DMT", "Tile", "None", 1, 1, 0, 0),
 ("273", "Tile", "H", "Tile", "None", 1, 1, 0, 0),
 ("641 644 645 647 649 739", "Tile", "TY", "Fill", "Tile", 1, 1, 0, 0),
 ("658", "Tile", "D", "Tile", "None", 1, 1, 0, 0),
 ("1861 1862 1863 1864", "Tile", "AH", "Tile", "Fill", 1, 1, 0, 0),
 ("1865 1866 1867 1868", "Tile", "", "Tile", "Fill", 1, 1, 0, 0),
 ("1869 1870 1871 1872", "Tile", "C", "Tile", "Fill", 1, 1, 0, 0),
 ("1873", "Tile", "DY", "Tile", "Fill", 1, 1, 0, 0),
 ("1874 1875 1876 1877", "Tile", "S", "Tile", "Fill", 1, 1, 0, 0),
 ("1878 1879 1880 1881", "Tile", "A", "Tile", "Fill", 1, 1, 0, 0),
 ("1882 1883 1884 1885", "Tile", "FH", "Tile", "Fill", 1, 1, 0, 0),
 # centre pieces inside large structures
 ("85 86 87 97", "Motif", "DH", "Detail", "None", .6, 1.3, 0, 360),
 ("180 181 182", "Motif", "DY", "Detail", "None", .6, 1.3, 0, 360),
 ("137 138 139", "Motif", "TYS", "Detail", "None", .6, 1.2, 0, 360),
 ("394 395 396", "Motif", "TMYC", "Detail", "None", .6, 1.2, 0, 60),
 ("3636 3622", "Motif", "MGNI", "Detail", "None", .5, 1.3, 0, 0),
 ("3624", "Motif", "MGCIN", "Detail", "None", .6, 1.6, 0, 0),
 ("3639", "Motif", "MINT", "Detail", "None", .5, 1.3, 0, 45),
 ("1055 1056 1057", "Motif", "ST", "Detail", "None", .7, 1.2, 0, 360),
 ("1058 1059 1060", "Motif", "S", "Detail", "None", .7, 1.6, 0, 360),
 ("3625", "Motif", "S", "Detail", "None", .6, 1.2, 0, 20),
 ("1596 1597", "Motif", "H", "Detail", "None", .9, 1.7, 0, 0),
 ("222 223 224", "Motif", "A", "Detail", "None", .5, 1.0, 0, 360),
 ("154 155 156", "Motif", "", "Detail", "None", .6, 1.1, 0, 120),
 ("1936 1937", "Motif", "F", "Detail", "Accent", .7, 1.2, 0, 0),
 # standing on top of blocks and the ground
 ("907 908 909 910", "Surface", "AC", "Detail", "None", .6, 1.0, 0, 0),
 ("1919 1920 1921", "Surface", "A", "Detail", "Tile", .6, 1.0, 0, 0),
 ("939", "Surface", "A", "Accent", "Detail", .7, 1.0, 0, 0),
 ("940 941 942", "Surface", "AC", "Detail", "None", .5, .9, 0, 0),
 ("406 407 408 414", "Surface", "A", "Detail", "None", .8, 1.3, 0, 0),
 ("123 124 125 126 127", "Surface", "H", "Detail", "None", .6, 1.0, 0, 0),
 ("461 462 463 464 465", "Surface", "", "Detail", "None", .6, 1.0, 0, 0),
 ("134 190", "Surface", "GNMT", "Detail", "None", .6, 1.0, 0, 0),
 ("151 152 153", "Surface", "", "Detail", "None", .6, .9, 0, 0),
 ("450 451 452", "Surface", "DY", "Detail", "None", .5, .8, 0, 0),
 ("1936 1938 1939", "Surface", "FH", "Detail", "Accent", .6, 1.1, 0, 0),
 ("2864 2865", "Surface", "FH", "Detail", "Accent", .6, 1.0, 0, 0),
 ("3086 3088", "Surface", "CS", "Detail", "Tile", .6, 1.1, 0, 0),
 ("1473 1496", "Surface", "SADH", "Tile", "Detail", .7, 1.2, 0, 0),
 ("3083 3085", "Surface", "MITYNG", "Tile", "Detail", .8, 1.4, 0, 0),
 ("3081", "Surface", "MITD", "Tile", "Detail", .8, 1.2, 0, 0),
 # hanging from the underside of blocks (drawn upside down)
 ("41 110", "Hanging", "DH", "Detail", "None", .6, 1.0, 0, 0),
 ("106 107", "Hanging", "DYT", "Detail", "None", .6, .9, 0, 0),
 ("134 190", "Hanging", "GNMI", "Detail", "None", .6, 1.0, 0, 0),
 ("941 942", "Hanging", "CS", "Detail", "None", .7, 1.1, 0, 0),
 ("406 407 414", "Hanging", "A", "Detail", "None", .8, 1.3, 0, 0),
 ("153", "Hanging", "F", "Detail", "None", .6, .9, 0, 0),
 # far background silhouettes standing on the horizon
 ("113 114 115", "Skyline", "MYDNIT", "BgA", "None", 1.2, 2.6, 0, 0),
 ("18 19 20", "Skyline", "HFCS", "BgA", "None", 1.2, 2.8, 0, 0),
 ("48 49", "Skyline", "AG", "BgA", "None", 1.2, 2.6, 0, 0),
 # large floating background shapes
 ("85 86", "BgLarge", "DH", "BgA", "None", 1.0, 2.6, 0, 360),
 ("137 138", "BgLarge", "TYN", "BgA", "None", 1.0, 2.4, 0, 360),
 ("997 998 999 1000", "BgLarge", "TSNG", "BgB", "None", .9, 2.0, 0, 360),
 ("394 395", "BgLarge", "MTYC", "BgA", "None", 1.0, 2.4, 0, 60),
 ("222 223", "BgLarge", "A", "BgA", "None", .9, 1.9, 0, 360),
 ("129 130", "BgLarge", "AC", "BgA", "None", .9, 2.0, 0, 0),
 ("3636", "BgLarge", "MGIN", "BgA", "None", 1.0, 3.2, 0, 0),
 ("3637", "BgLarge", "IGSF", "BgA", "None", .8, 2.6, 0, 0),
 ("3638 3639", "BgLarge", "MINY", "BgA", "None", .8, 2.8, 0, 45),
 ("1058 1059", "BgLarge", "S", "BgA", "None", 1.5, 3.2, 0, 360),
 ("154 155", "BgLarge", "", "BgA", "None", 1.2, 2.6, 0, 120),
 ("3628", "BgLarge", "FH", "BgA", "None", 1.5, 3.5, 0, 360),
 # small floating details
 ("1764", "BgSmall", "MGNFSHA", "Accent", "None", .4, 1.1, 0, 0),
 ("1765", "BgSmall", "MTY", "Accent", "None", .6, 1.2, 0, 45),
 ("1766", "BgSmall", "HTM", "Accent", "None", .5, 1.2, 0, 360),
 ("1767 1768", "BgSmall", "TYD", "Accent", "None", .6, 1.2, 0, 0),
 ("916 917", "BgSmall", "MINYD", "Accent", "None", .3, .8, 0, 45),
 ("3624", "BgSmall", "CGNS", "Accent", "None", .15, .4, 0, 0),
 ("3625", "BgSmall", "S", "Accent", "None", .15, .4, 0, 40),
 # energy accents in open space
 ("1697", "Accent", "NTY", "Accent", "Accent", .8, 1.3, 0, 360),
 ("2888 2889 2890 2891", "Accent", "NS", "Accent", "Accent", .8, 1.3, 0, 360),
 ("1000", "Accent", "*", "Accent", "None", .6, 1.1, 0, 360),
 # shapes of the particles: simple, sharp and made for decoration
 ("3801 3802 3804 3805 3806 3807 3808", "BgSmall", "MIY", "Accent", "None", .4, 1.0, 0, 45),
 ("3865 3866 3869", "BgSmall", "MTI", "Accent", "None", .5, 1.1, 0, 90),
 ("3804 3809 3827 3841 3842 3843 3883", "BgSmall", "GNS", "Accent", "None", .5, 1.2, 0, 40),
 ("3889 3890 3891 3892 3930 3933 3943 3950", "BgSmall", "TYI", "Accent", "None", .5, 1.1, 0, 0),
 ("3819 3821 3951", "BgSmall", "NY", "Accent", "None", .5, 1.1, 0, 20),
 ("3826 3830 3836 3897 3898", "BgSmall", "HF", "Accent", "None", .6, 1.3, 0, 20),
 ("3834 3870 3872 3905 3912 3945", "BgSmall", "H", "Accent", "None", .6, 1.2, 0, 30),
 ("3814 3868 3885 3886 3887 3916", "BgSmall", "C", "Accent", "None", .5, 1.3, 0, 90),
 ("3901 3902 3904 3910 3835 3953", "BgSmall", "S", "Accent", "None", .5, 1.3, 0, 40),
 ("3896 3897 3899 3900 3946", "BgSmall", "A", "Accent", "None", .5, 1.2, 0, 60),
 ("3874 3908 3935 3938 3939 3947 3954", "BgSmall", "DT", "Accent", "None", .5, 1.2, 0, 90),
 ("3864 3867 3882 3883 3907 3911", "BgSmall", "", "Accent", "None", .5, 1.2, 0, 90),
 ("3839 3840 3846 3894 3915", "BgSmall", "G", "Accent", "None", .6, 1.3, 0, 90),
 ("3836 3842 3887 3908", "Motif", "FN", "Detail", "None", 1.7, 3, 0, 90),
 ("3830 3826", "Motif", "FH", "Detail", "None", 1.8, 3, 0, 0),
 ("3834 3944 3945 3927 3870", "Motif", "", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3834 3905 3955", "Motif", "H", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3814 3868 3886 3887 3916", "Motif", "C", "Detail", "None", 1.8, 3, 0, 60),
 ("3901 3902 3910 3907 3864", "Motif", "S", "Detail", "None", 1.7, 3, 0, 30),
 ("3899 3946 3868 3920", "Motif", "A", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3908 3890 3891 3910 3943", "Motif", "TY", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3950 3951 3930 3954", "Motif", "Y", "Detail", "None", 1.7, 2.6, 0, 0),
 ("3943 3947 3929 3938", "Motif", "D", "Detail", "None", 1.7, 2.6, 0, 0),
 ("3911 3895 3882 3864", "Motif", "", "Detail", "None", 1.7, 3, 0, 90),
 ("3894 3839 3907 3955", "Motif", "", "Detail", "None", 1.8, 3, 0, 0),
 ("3806 3807 3865 3869 3889 3935 3938", "Motif", "MI", "Detail", "None", 1.6, 2.6, 0, 0),
 ("3804 3809 3821 3841 3951", "Motif", "GN", "Detail", "None", 1.7, 2.8, 0, 0),
 # plants, crystals, flames and splashes on the ground
 ("3917 3918 3919 3920 3921", "Surface", "A", "Detail", "None", .9, 1.6, 0, 0),
 ("3918 3921", "Surface", "HF", "Detail", "None", .9, 1.6, 0, 0),
 ("3922 3923 3924 3925", "Surface", "CG", "Detail", "None", .9, 1.5, 0, 0),
 ("906", "Surface", "AFC", "Detail", "None", .7, 1.2, 0, 0),
 ("924 923", "Surface", "FH", "Detail", "Accent", .5, .8, 0, 0),
 ("2033", "Surface", "CS", "Detail", "Accent", .3, .55, 0, 0),
 ("2031", "Surface", "N", "Detail", "Accent", .4, .7, 0, 0),
 ("1510 1511 1512", "Surface", "DSH", "Detail", "Tile", .4, .7, 0, 0),
 ("3805 3806 3938 3939 3943", "Surface", "MTIYD", "Detail", "None", .7, 1.2, 0, 0),
 ("3918 3921", "Hanging", "HFA", "Detail", "None", .9, 1.5, 0, 0),
 ("2033", "Hanging", "CS", "Detail", "Accent", .3, .55, 0, 0),
 ("3919 3920", "Hanging", "A", "Detail", "None", .9, 1.5, 0, 0),
 # light effects in open space
 ("3966 3967 3968 3973", "Accent", "GMNSI", "Accent", "None", .8, 1.5, 0, 45),
 ("3961 3964 3965 3976", "Accent", "GSCI", "Accent", "None", .8, 1.6, 0, 0),
 ("3970 3971 3972 3985", "Accent", "FH", "Accent", "None", .8, 1.6, 0, 90),
 ("3986 3987", "Accent", "FHD", "Accent", "None", .8, 1.5, 0, 90),
 ("3975 3977", "Accent", "YTN", "Accent", "None", .9, 1.6, 0, 90),
 ("3989 3990 3979", "Accent", "S", "Accent", "None", 1.0, 1.8, 0, 180),
 ("3974", "Accent", "TYD", "Accent", "None", .8, 1.4, 0, 45),
 ("3841 3843", "Accent", "CA", "Accent", "None", .7, 1.3, 0, 30),
 # Aqua, Candy, Halloween, Christmas, Desert
 ("1874 1875 1876 1877", "Tile", "Q", "Tile", "Fill", 1, 1, 0, 0),
 ("1820", "Tile", "KX", "Tile", "None", 1, 1, 0, 0),
 ("1861 1862 1863 1864", "Tile", "WE", "Tile", "Fill", 1, 1, 0, 0),
 ("1865 1866 1867 1868", "Tile", "XEW", "Tile", "Fill", 1, 1, 0, 0),
 ("1878 1879 1880 1881", "Tile", "X", "Tile", "Fill", 1, 1, 0, 0),
 ("3807 3838 3877 3895 3897 3905 3922 3945", "Motif", "Q", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3804 3819 3821 3865 3868 3894 3899", "Motif", "K", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3834 3901 3944 3945 3952 3955", "Motif", "W", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3804 3814 3868 3885 3886", "Motif", "X", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3834 3835 3836 3842 3870 3945", "Motif", "E", "Detail", "None", 1.7, 2.8, 0, 0),
 ("3917 3919 3920 3921 3922 3923", "Surface", "Q", "Detail", "None", .9, 1.6, 0, 0),
 ("907 908 909 910", "Surface", "QKX", "Detail", "None", .6, 1.0, 0, 0),
 ("3804 3819 3821 3920", "Surface", "K", "Detail", "None", .8, 1.2, 0, 0),
 ("3918 3921 3944", "Surface", "WE", "Detail", "None", .9, 1.5, 0, 0),
 ("123 124 125 126 127 406 407 408", "Surface", "W", "Detail", "None", .6, 1.0, 0, 0),
 ("3086 3088 1510 1511 1512", "Surface", "XE", "Detail", "Tile", .4, .7, 0, 0),
 ("3919 3920 3921", "Hanging", "Q", "Detail", "None", .9, 1.5, 0, 0),
 ("41 110", "Hanging", "WX", "Detail", "None", .6, 1.0, 0, 0),
 ("941 942", "Hanging", "KX", "Detail", "None", .7, 1.1, 0, 0),
 ("3918 3921", "Hanging", "WE", "Detail", "None", .9, 1.5, 0, 0),
 ("1764", "BgSmall", "QKWXE", "Accent", "None", .4, 1.1, 0, 0),
 ("3802 3807 3897", "BgSmall", "Q", "Accent", "None", .4, 1.0, 0, 0),
 ("3802 3804 3819 3821 3899", "BgSmall", "K", "Accent", "None", .5, 1.1, 0, 30),
 ("3834 3901 3904 3952", "BgSmall", "W", "Accent", "None", .5, 1.2, 0, 20),
 ("3814 3868 3885 3886 3887", "BgSmall", "X", "Accent", "None", .4, 1.1, 0, 90),
 ("3828 3835 3898", "BgSmall", "E", "Accent", "None", .5, 1.1, 0, 40),
 ("3961 3964 3965", "Accent", "Q", "Accent", "None", .8, 1.6, 0, 0),
 ("3966 3967 3968", "Accent", "KXE", "Accent", "None", .8, 1.5, 0, 45),
 ("3979 3989 3990", "Accent", "W", "Accent", "None", 1.0, 1.8, 0, 180),
 # NULL and Nullscapes
 ("1820 259", "Tile", "L", "Tile", "None", 1, 1, 0, 0),
 ("266", "Tile", "P", "Tile", "None", 1, 1, 0, 0),
 ("1873", "Tile", "P", "Tile", "Fill", 1, 1, 0, 0),
 ("3636 3622 3624 3639", "Motif", "L", "Detail", "None", .5, 1.3, 0, 0),
 ("394 395 396 3639", "Motif", "P", "Detail", "None", .6, 1.2, 0, 60),
 ("134 190", "Surface", "LP", "Detail", "None", .6, 1.0, 0, 0),
 ("450 451 452", "Surface", "P", "Detail", "None", .5, .8, 0, 0),
 ("941 942", "Hanging", "L", "Detail", "None", .7, 1.1, 0, 0),
 ("41 110", "Hanging", "P", "Detail", "None", .6, 1.0, 0, 0),
 ("1764", "BgSmall", "LP", "Accent", "None", .4, 1.1, 0, 0),
 ("3966 3967 3968 3973", "Accent", "L", "Accent", "None", .8, 1.5, 0, 45),
 ("3974 3975 3977", "Accent", "P", "Accent", "None", .8, 1.4, 0, 45),
 # Nine Circles and Final Fantasy
 ("259", "Tile", "R", "Tile", "None", 1, 1, 0, 0),
 ("1820", "Tile", "V", "Tile", "None", 1, 1, 0, 0),
 ("85 86 87 97", "Motif", "R", "Detail", "None", .6, 1.3, 0, 360),
 ("3804 3819 3821 3899", "Motif", "V", "Detail", "None", 1.7, 2.8, 0, 0),
 ("134 190", "Surface", "RV", "Detail", "None", .6, 1.0, 0, 0),
 ("450 451 452", "Surface", "R", "Detail", "None", .5, .8, 0, 0),
 ("123 124 125 126 127", "Surface", "V", "Detail", "None", .6, 1.0, 0, 0),
 ("41 110", "Hanging", "R", "Detail", "None", .6, 1.0, 0, 0),
 ("134 190", "Hanging", "V", "Detail", "None", .6, 1.0, 0, 0),
 ("85 86", "BgLarge", "R", "BgA", "None", 1.0, 2.6, 0, 360),
 ("1764", "BgSmall", "R", "Accent", "None", .4, 1.1, 0, 0),
 ("916 917", "BgSmall", "RV", "Accent", "None", .3, .8, 0, 45),
 ("3966 3967 3968 3973", "Accent", "RV", "Accent", "None", .8, 1.5, 0, 45),
]
ORB = {1886: 36, 1887: 18, 1888: 60}  # measured: these have an empty main sprite
out, seen = [], {}
for ids, cat, styles, base, det, smin, smax, rmin, rmax in SPEC:
    mask = sum(1 << i for i, c in enumerate(ORDER) if styles == "*" or c in styles)
    if not mask: continue  # only used by a style that is gone
    for i in map(int, ids.split()):
        r = dump.get(i)
        assert r, f"object {i} does not exist"
        assert r["type"] == "7" and r["trigger"] == "0", f"object {i} is not decoration"
        if (i, cat) in seen:  # more styles for the same object
            n = seen[i, cat]
            out[n][2] |= mask
            continue
        seen[i, cat] = len(out)
        w, h = (ORB[i],) * 2 if i in ORB else (float(r["w"]), float(r["h"]))
        out.append([i, cat, mask, f'Role::{base}, Role::{det}, {w:g}, {h:g}, {smin}, {smax}, {rmin}, {rmax}}},'])
(here.parent / "src" / "ObjectTable.inc").write_text(
    "// Generated by tools/gen_database.py from a dump of Geometry Dash 2.2091. Do not edit.\n"
    "// id, category, styles, base role, detail role, width, height, scale min/max, rotation min/max\n"
    + "\n".join(f"{{{i}, Category::{c}, 0x{m:06x}, {rest}" for i, c, m, rest in out).replace("0x1fffff", "AllStyles") + "\n")
print(len(out), "entries,", len({i for i, _ in seen}), "unique ids")
