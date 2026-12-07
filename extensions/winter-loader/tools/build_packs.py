"""Build the bundled WMOD v1 packages from the catalogue artwork and tool definitions."""
from pathlib import Path
import json
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "packs"
OUT.mkdir(exist_ok=True)
entries = []
def add(key, name, kind, description, **data):
    manifest = dict(wmod=1, id="studio."+key, name=name, author="Winter Studio",
                    version="1.0.0", type=kind, description=description, **data)
    target = OUT / (manifest["id"]+".wmod")
    entry = zipfile.ZipInfo("manifest.json", (2020,1,1,0,0,0))
    entry.compress_type = zipfile.ZIP_DEFLATED
    with zipfile.ZipFile(target, "w") as archive:
        archive.writestr(entry, json.dumps(manifest, separators=(",", ":"), ensure_ascii=False))
    entries.append(target)

# Hand-drawn repeat tiles. Row zero faces the upper side of the platform.
materials = [
 ("cloister","Cloister Arches","432f32 865b45 ceb07c ecd895","11111111/22222222/11222111/12000211/20000021/20000021/21000121/22222222"),
 ("forge","Forge Grate","271e28 4b383f a1492e f4aa50","11111111/12121212/21212121/12232212/21232121/12121212/21212121/11111111"),
 ("delft","Delft Ceramic","e3ebec 92bdd0 357394 24445b","20022002/01011010/00122100/21233212/21233212/00122100/01011010/20022002"),
 ("terrace","Terraced Field","384865 4f855e 9eb66a f7d487","00011100/00122210/01233321/12311132/23200023/32000002/20000000/00000000"),
 ("glasshouse","Glasshouse","182e39 3b6974 91bca8 d4e7ca","22222222/21001012/21010112/21101112/21011112/21001112/21000112/22222222"),
 ("obsidian","Obsidian Seam","171520 332742 805892 dfafd3","00001100/00012210/00121000/01210000/02100001/12000012/21000121/10001210"),
 ("circuit","Circuit Grove","122731 2c5956 69aa88 d5de83","00000130/02222210/02000000/02003300/02222100/00000100/01111100/03000000"),
 ("reef","Tidepool Reef","142d42 276078 54a6a7 e9ba86","00000000/00002100/01002020/02102200/00212203/10222012/21221222/11111111"),
 ("paper","Paper Lanterns","302535 794658 e99170 f8d598","11111111/00100100/01211210/02322320/02322320/01211210/00100100/00000000"),
 ("copper","Verdigris Plate","2a3031 536454 9e7954 d3b781","33333331/32111121/21111111/21122111/21122111/21111111/32111121/11111111"),
 ("radar","Radar Sweep","101e21 23403e 45806d bbd991","00011000/00100100/01000110/10001201/10023101/01200110/00100100/00011000"),
 ("aurora","Aurora Fold","181b36 36456b 578b96 a0d9c0","00000011/00000123/00001231/00012310/00123100/01231000/12310000/23100000"),
 ("parquet","Herringbone","3a2c2d 76523d b6855e d9ac76","12221000/21222100/02122210/00212221/10021222/21002122/22100212/22210021"),
 ("quarry","Slate Quarry","242d3e 424f63 78859b aca196","00000000/12220122/11110111/11110111/00000000/22012222/11011111/11011111"),
 ("lattice","Honeycomb","382735 754351 c78057 f0c682","00222200/02000020/20000002/20033002/20033002/20000002/02000020/00222200"),
 ("ice","Frozen Stream","203557 3b668a 76adba d3f3e7","00001110/00012210/00123200/01232000/12320001/23200012/32000123/20001232"),
]
for key,name,colors,art in materials:
    add(key,name,"material","Repeat "+name.lower()+" across platform faces or place a swatch in the editor.",
        colors=colors.split(),rows=art.split("/"),span=2)

stamps = [
 ("keep","Watchtower","454256 91857a d7bf94 b85c50","1.1.1.1/1111111/.21112./.21012./.21112./.21012./1111111"),
 ("lantern","Hanging Lantern","433745 916457 e8aa67 fce1a1","...0.../..010../.11111./.12321./.12321./.12221./..111../...0..."),
 ("mill","Mill Wheel","352f3c 835d46 b98955 f0cf91","..111../.12221./1201021/1213121/1201021/.12221./..111.."),
 ("pines","Alpine Pines","293d48 4a705a 80a977 c5cc99","...2.../..121../.01210./..121../.01210./0121210/...0..."),
 ("heron","Marsh Heron","273c45 567c85 b6cec5 e8a967","....22./...2203/....2../.1222../12221../..0.0../..0.0.."),
 ("compass","Compass Rose","3b4454 c69054 e6cf91 e9e2bf","...3.../...2.../.1.21../..232../.112211/...1.../...1..."),
 ("mushroom","Glowcap","402d49 875075 d993ab b7ddc5","..111../.12221./1223221/1111111/...3.../...3.../..333.."),
 ("comet","Comet Trail","393659 756096 c294bd fbe7b2","......2/....22./...221./.1221../1231.../.21..../......."),
 ("koi","Pond Koi","404655 cb794c f0c78a f7ead4","..3..../.132.../123323./.312213/..3321./....21./.....3."),
 ("pump","Steam Pump","303b44 596167 9b826b cbb18c","...11../...13../.2211../121111./1233121/1211111/.11111."),
 ("window","Abbey Window","4c435d a98594 e7bb8e 8eb6bf","...1.../..131../.13231./.13131./.12121./.13131./1111111"),
 ("signal","Rail Signal","2a3640 697e84 d75e54 c4d783","..111../..121../..131../..111../...0.../...0.../..111.."),
 ("sat","Orbit Dish","35334b 687490 a2b6cb e5e2ce",".....3./.1..2../.12.2../..122../...21../...1.../..111.."),
 ("sprout","Seedling","32443a 648859 9aba6d c6d38e",".....2./....21./.22.1../..121../...1.../...1.../..000.."),
 ("crane","Harbor Crane","394454 786854 b39767 e7c895","..22222/..21..0/..21..0/..21..0/..21.22/..21.22/.1111.."),
 ("torch","Beacon Flame","453040 98574c dc8151 ffce7d","...2.../..22.../.2322../.23321./.11111./..010../..010..")]
for key,name,colors,art in stamps:
    add(key,name,"stamp","Place an editable "+name.lower()+" at the selected anchor.",colors=colors.split(),rows=art.split("/"),span=3)
huds=[
 ("split","Split Timer","percent time","top-left","a4ded2"),("attempts","Attempt Ledger","attempt best","top-right","e9c891"),
 ("jump","Jump Counter","jumps","bottom-left","c9d7fe"),("pace","Practice Clock","mode time","top-left","b7df99"),
 ("pb","Personal Best","percent best","top-right","e5b7cd"),("input","Input Session","jumps time attempt","bottom-right","8dd9e0"),
 ("quiet","Quiet Percent","percent","bottom-left","eae3d8"),("rundesk","Run Desk","mode attempt percent time","top-left","fed0a3")]
for key,name,fields,anchor,color in huds:
    add(key,name,"hud","Show "+", ".join(fields.split())+" during gameplay.",fields=fields.split(),anchor=anchor,color=color)
for key,name,ids in [
 ("rings","Select Jump Rings",[36,84,141,1022,1333,1704,1751]),
 ("portals","Select Mode Portals",[12,13,47,111,660,745,1331,1933]),
 ("speed","Select Speed Changes",[200,201,202,203,1334]),("triggers","Select Colour and Pulse",[899,1006]),
 ("pads","Select Jump Pads",[35,67,140,1332]),("starts","Find Start Positions",[31])]:
    add(key,name,"select","Select matching editable objects on the current editor layer.",objects=ids)
for key,name,target in [
 ("textures","Texture Loader","geode.texture-loader"),("devtools","DevTools","geode.devtools"),
 ("globed","Globed","dankmeme.globed2"),("jukebox","Jukebox","fleym.nongd"),
 ("qol","QOLMod","thesillydoggo.qolmod"),("eclipse","Eclipse","eclipse.eclipse-menu"),
 ("nodeids","Node IDs","geode.node-ids"),("editortabs","EditorTab API","alphalaneous.editortab_api")]:
    add(key,name,"geode","Open the original mod's page in the Geode Index.",mod=target)
if __name__=="__main__":
    print(f"{len(entries)} WMOD packages")

