"""Original item sprites. One pixel per character, centred on a 16px cell."""
from PIL import Image


def sprite(rows, colours):
    width, height = len(rows[0]), len(rows)
    assert max(width, height) <= 16 and all(len(row) == width for row in rows), rows
    img = Image.new('RGBA', (16, 16))
    palette = {k: bytes.fromhex(v) for k, v in zip('123456789', colours.split())}
    for y, row in enumerate(rows):
        for x, code in enumerate(row):
            if code != '.':
                img.putpixel(((16-width)//2+x, (16-height)//2+y), (*palette[code], 255))
    return img


def gravity_unit():
    return sprite((
        '......1111......',
        '11...145541...11',
        '1511143223411151',
        '1485531661355841',
        '1348836996388431',
        '.12313699631321.',
        '..141346643141..',
        '.15481344318451.',
        '.14371122117341.',
        '..137421124731..',
        '...131.11.131...',
        '....1......1....',
        '......1881......',
        '.....18..81.....',
    ), '101624 263349 405572 728fa7 cee2ec 1dd6bf 7141ac b191ff efffff')


# Ingot colours run from the outline to the narrow reflection on the top
# edge. Keep the end cap, long bevel and sloped top legible at hotbar scale.
def ingot(colours):
    return sprite((
        '........1111..',
        '......1156751.',
        '....1156776551',
        '..115677665431',
        '.1567766543331',
        '15677654333421',
        '1455543334211.',
        '13444334211...',
        '123333211.....',
        '.122211.......',
        '..111.........',
    ), colours)


def alloy(colours):
    # A ring of folded wire, with two bright contact tabs on the rim.
    return sprite((
        '.....1111.....',
        '...11577511...',
        '..1576544651..',
        '.156411114561.',
        '.1741....1451.',
        '1561..11..1461',
        '15511177111451',
        '14433266233431',
        '12411144111421',
        '.1431.11.1341.',
        '.125411114531.',
        '..1245665431..',
        '...11233211...',
        '.....1111.....',
    ), colours)


def dust(colours, dirty=False):
    # Strata read as a small heap. Dirty dust has a visible dark rind.
    return sprite((
        '......11......',
        '.....1771..1..',
        '...1154651....',
        '..157565541...',
        '..1644543651..',
        '.154365434451.',
        '16556445335341',
        '13543434433221' if not dirty else '12245422442221',
        '.123332322211.' if not dirty else '.112222122111.',
        '..111111111...',
    ), colours)


def pellet(colours):
    return sprite((
        '...11111....',
        '..15677511..',
        '.1576546451.',
        '156444554451',
        '174455543341',
        '164555433341',
        '145554333321',
        '144433333321',
        '.1433333321.',
        '.123333221..',
        '..1122211...',
        '....111.....',
    ), colours)


def crystal(colours):
    return sprite((
        '.....11.....',
        '....1761....',
        '...176551...',
        '..17665541..',
        '.1766655441.',
        '.1645564321.',
        '.1554654321.',
        '.1554654321.',
        '.1454654321.',
        '.1454654321.',
        '..14554321..',
        '...134421...',
        '....1321....',
        '.....11.....',
    ), colours)


def shard(colours):
    return sprite((
        '..........11',
        '........1751',
        '......117641',
        '.....1676541',
        '....1766531.',
        '....176431..',
        '...1765431..',
        '..1755431...',
        '.1754311....',
        '156431......',
        '14221.......',
        '.11.........',
    ), colours)


def clump(colours):
    return sprite((
        '......1111...',
        '.....167651..',
        '..1115754431.',
        '.17654435221.',
        '1766542365431',
        '1564436766431',
        '1443215544331',
        '.12234433221.',
        '...11222211..',
        '.....1111....',
    ), colours)


def slurry(colours, clean):
    # Clear flask, mineral liquid and a distinct white glint when washed.
    return sprite((
        '...111111...',
        '...188881...',
        '...112211...',
        '....1981....',
        '....1981....',
        '...198881...',
        '..19876681..' if clean else '..19854481..',
        '.1955554431.' if clean else '.1944343321.',
        '195554444381' if clean else '194343332281',
        '194444494381' if clean else '184333232281',
        '184444999381' if clean else '183232223281',
        '.1833339381.' if clean else '.1822322281.',
        '..18888881..',
        '...111111...',
    ), colours + ' 85bbcd ebffff')


def circuit(advanced):
    # Shared footprint and gold contacts. Red solder mask for the upgrade.
    board = '3f1426 752037 ac3044 dc524a ff9575' if advanced else '0e2930 124331 157055 209466 4dd880'
    return sprite((
        '.111111111111.',
        '15555555555441',
        '14733433733731',
        '14337111173431',
        '14441888613431',
        '15571899117431',
        '14331899117551',
        '14341666114331',
        '14447111173431',
        '13343373433421',
        '12772277227721',
        '.111111111111.',
    ), board + ' 496184 f5bf51 89b8d5 cdf7ff')


def upgrade(glyph, colours):
    # Shared sockets. The centre reads independently of colour.
    return sprite((
        '.11111111111.',
        '1544444444431',
        '1411111111131',
        *('141' + row + '131' for row in glyph),
        '1311111111131',
        '1333333333321',
        '.11111111111.',
    ), '121e2a 253245 506478 8ea1b3 d2dfeb ' + colours)


def materials():
    steel = '131822 292f3b 3e4859 596679 798798 9caab9 c3d2de'
    osmium = '152741 27446b 3e628a 5e88b6 85aed4 b2d7f3 e0f5ff'
    iron = '382425 865143 ac7460 ce9781 e3bba2 ffdec0 fff0dd'
    gold = '432003 984008 c46d0c eba625 f9c63d ffe467 fff8c7'
    red = '3b111e 7b1722 aa1e2c d52a34 f45047 ff8667 ffcba3'
    aqua = '0b2a39 135067 147f90 1ba9af 36dfd1 8ff8e8 dcfffb'
    result = {
        'steel_ingot': ingot(steel),
        'osmium_ingot': ingot(osmium),
        'enriched_iron': ingot('302022 573435 845b55 a77768 c69784 e0bcaa f9e7d1'),
        'enriched_carbon': pellet('100f16 1e1c25 35343f 4a4955 676873 94979e c7cbd3'),
        'enriched_redstone': pellet(red),
        'enriched_diamond': pellet(aqua),
        'infused_alloy': alloy(red),
        'reinforced_alloy': alloy(aqua),
        'steel_dust': dust(steel),
        'bio_fuel': dust('17280d 314624 447225 6e9633 93b939 c7dc5f e6f9b1'),
        'substrate': pellet('21321c 344c1b 558029 80a82f a6d445 d2ed7c effdc4'),
        'gravity_unit': gravity_unit(),
        'basic_circuit': circuit(False),
        'advanced_circuit': circuit(True),
        'speed_upgrade': upgrade(('1118111','1188711','1876671','1711171','1118111','1188711','1876671'),
                                 'bb303b f44b47 ffad7d'),
        'energy_upgrade': upgrade(('1111871','1118711','1187111','1877761','1117611','1176111','1761111'),
                                  '22b849 76e852 daff81'),
        'muffling_upgrade': upgrade(('1118111','1188111','1877171','1877117','1877171','1177111','1117111'),
                                    '7276a9 b788ed f0d8ff'),
    }
    for metal, palette in (('iron', iron), ('gold', gold), ('osmium', osmium)):
        result[metal + '_dust'] = dust(palette)
        result[metal + '_clump'] = clump(palette)
        result[metal + '_shard'] = shard(palette)
        result[metal + '_crystal'] = crystal(palette)
        result[metal + '_slurry'] = slurry(palette, False)
        result[metal + '_clean_slurry'] = slurry(palette, True)
        dirty = '181921 332f32 4c4847 ' + ' '.join(palette.split()[1:5])
        result[metal + '_dirty_dust'] = dust(dirty, True)
    return {'zerom_' + key: image for key, image in result.items()}
