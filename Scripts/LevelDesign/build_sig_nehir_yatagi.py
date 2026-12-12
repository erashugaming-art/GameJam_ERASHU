# Builds the "Sig Nehir Yatagi" survivor blockout map in its own folder.
# Touches nothing outside /Game/LevelDesign/SigNehirYatagi.
import unreal, math, random, os

random.seed(7)
ROOT = '/Game/LevelDesign/SigNehirYatagi'
MATS = ROOT + '/Materials'
MAP = ROOT + '/L_SigNehirYatagi'

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
counts = {}

def log(*a):
    unreal.log_warning('[SWAMP] ' + ' '.join(str(x) for x in a))

if eal.does_directory_exist(ROOT):
    if os.environ.get('SWAMP_REBUILD') == '1':
        log('rebuilding: deleting', ROOT)
        eal.delete_directory(ROOT)
    else:
        raise RuntimeError('[SWAMP] ' + ROOT + ' already exists, refusing to overwrite')

# ---------- materials ----------
def lin(h):
    return [((int(h[i:i + 2], 16) / 255.0) ** 2.2) for i in (1, 3, 5)]

def base_material():
    m = at.create_asset('M_LD_Renk', MATS, unreal.Material, unreal.MaterialFactoryNew())
    c = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, 0)
    c.set_editor_property('parameter_name', 'Renk')
    c.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
    r = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 200)
    r.set_editor_property('parameter_name', 'Puruzluluk')
    r.set_editor_property('default_value', 0.85)
    e = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 320)
    e.set_editor_property('parameter_name', 'Parlama')
    e.set_editor_property('default_value', 0.0)
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 320)
    mel.connect_material_expressions(c, '', mul, 'A')
    mel.connect_material_expressions(e, '', mul, 'B')
    mel.connect_material_property(c, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(r, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    return m

BASE = base_material()

def mi(name, hexc, rough=0.85, glow=0.0):
    inst = at.create_asset('MI_LD_' + name, MATS, unreal.MaterialInstanceConstant,
                           unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst, BASE)
    r, g, b = lin(hexc)
    mel.set_material_instance_vector_parameter_value(inst, 'Renk', unreal.LinearColor(r, g, b, 1))
    mel.set_material_instance_scalar_parameter_value(inst, 'Puruzluluk', rough)
    if glow:
        mel.set_material_instance_scalar_parameter_value(inst, 'Parlama', glow)
    eal.save_loaded_asset(inst)
    return inst

M = {
    'kum': mi('Kum', '#e3bb8a'), 'yosun': mi('Yosun', '#93a65c'),
    'sig': mi('SigSu', '#3f8a86', 0.15), 'derin': mi('DerinSu', '#0f3439', 0.1),
    'dis': mi('DisSu', '#1d5a5f', 0.15), 'kaya': mi('Kaya', '#8f978a'),
    'saz': mi('Saz', '#6f8a3c'), 'saz_uc': mi('SazUcu', '#a8624a'),
    'odun': mi('Odun', '#7a5a40'), 'kok': mi('Kok', '#5a3f2c'),
    'camur': mi('Camur', '#6b5a3e', 0.6), 'nilufer': mi('Nilufer', '#7fa04e'),
    'yumurta': mi('Yumurta', '#f4a3b4'), 'kaynak': mi('KaynakTasi', '#7fe0d0', 0.4, 4.0),
    'sandik': mi('Sandik', '#b07a3c'), 'acik_kum': mi('AcikKum', '#f0cf9f'),
}

# ---------- level ----------
if not les.new_level(MAP):
    raise RuntimeError('[SWAMP] new_level failed')

CUBE = eal.load_asset('/Engine/BasicShapes/Cube')
CYL = eal.load_asset('/Engine/BasicShapes/Cylinder')
SPH = eal.load_asset('/Engine/BasicShapes/Sphere')
PLANE = eal.load_asset('/Engine/BasicShapes/Plane')

S = 24.0  # unreal units per sketch pixel; sketch is 1000 x 680, centre (500, 340)

def W(px, py, z=0.0):
    # screen up = +X, screen right = +Y (top-down camera looks along +X)
    return unreal.Vector(-(py - 340) * S, (px - 500) * S, z)

def mesh(name, shape, loc, scale, yaw=0.0, mat=None, collide=True, folder='', hidden=False):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(roll=0, pitch=0, yaw=yaw))
    a.set_actor_label(name)
    c = a.static_mesh_component
    c.set_static_mesh(shape)
    a.set_actor_scale3d(unreal.Vector(*scale))
    if mat:
        c.set_material(0, mat)
    if not collide:
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        c.set_editor_property('can_ever_affect_navigation', False)
    if hidden:
        a.set_actor_hidden_in_game(True)
    if folder:
        a.set_folder_path(folder)
    counts[folder] = counts.get(folder, 0) + 1
    return a

def ellipse_disc(name, px, py, hx, hy, top, thick, mat, collide=False, folder='', hidden=False):
    # flat cylinder whose top sits at z=top; hx/hy are pixel half sizes (sketch x / y)
    return mesh(name, CYL, W(px, py, top - thick / 2.0), (hy * 2 * S / 100, hx * 2 * S / 100, thick / 100.0),
                mat=mat, collide=collide, folder=folder, hidden=hidden)

def segment(name, shape, p1, p2, width, height, z, mat=None, collide=True, folder='', hidden=False, extra=1.0):
    a, b = W(*p1), W(*p2)
    dx, dy = b.x - a.x, b.y - a.y
    length = math.hypot(dx, dy) * extra
    mid = unreal.Vector((a.x + b.x) / 2, (a.y + b.y) / 2, z)
    return mesh(name, shape, mid, (length / 100.0, width / 100.0, height / 100.0),
                yaw=math.degrees(math.atan2(dy, dx)), mat=mat, collide=collide, folder=folder, hidden=hidden)

# ground: rounded rectangle 960 x 640 px (23 040 x 15 360 uu), corner radius 140 px
A, B, R = 480.0, 320.0, 140.0

def rounded_ground(tag, grow, top, mat, folder):
    a, b, r = A + grow, B + grow, R + grow
    t = 100.0
    mesh(tag + '_Orta1', CUBE, W(500, 340, top - t / 2), (2 * b * S / 100, 2 * (a - r) * S / 100, t / 100), mat=mat, folder=folder)
    mesh(tag + '_Orta2', CUBE, W(500, 340, top - t / 2 - 0.2), (2 * (b - r) * S / 100, 2 * a * S / 100, t / 100), mat=mat, folder=folder)
    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        ellipse_disc(tag + '_Kose%d' % i, 500 + sx * (A - R), 340 + sy * (B - R), r, r, top - 0.4, t, mat, True, folder)

rounded_ground('Zemin_Kum', 0, 0.0, M['kum'], 'Zemin')
rounded_ground('Zemin_YosunKenar', 14, -6.0, M['yosun'], 'Zemin')
mesh('Dis_Su', PLANE, unreal.Vector(0, 0, -40), (320, 420, 1), mat=M['dis'], folder='Zemin')

def inside(px, py, m=0.0):
    dx, dy = abs(px - 500), abs(py - 340)
    if dx > A - m or dy > B - m:
        return False
    ex, ey = max(dx - (A - R), 0), max(dy - (B - R), 0)
    return math.hypot(ex, ey) <= R - m

def perimeter(off, step=5):
    pts = []
    corners = [(A - R, B - R), (-(A - R), B - R), (-(A - R), -(B - R)), (A - R, -(B - R))]
    for q, (cx, cy) in enumerate(corners):
        for d in range(q * 90, q * 90 + 91, step):
            t = math.radians(d)
            pts.append((500 + cx + (R + off) * math.cos(t), 340 + cy + (R + off) * math.sin(t)))
    return pts

# invisible boundary walls just outside the moss edge
per = perimeter(22, 5)
for i in range(len(per)):
    p1, p2 = per[i], per[(i + 1) % len(per)]
    if math.dist(p1, p2) < 1:
        continue
    segment('Sinir_Duvar_%02d' % i, CUBE, p1, p2, 120, 600, 300, collide=True, folder='Sinir', hidden=True, extra=1.05)

# light patch at the start beach
ellipse_disc('Baslangic_Kumsali', 500, 330, 110, 70, 0.8, 2, M['acik_kum'], folder='Bolgeler/BaslangicKumsali')

# ---------- shallow river ----------
RIV = [(-20, 120), (110, 95), (210, 190), (300, 255), (390, 320), (410, 420), (520, 432), (640, 446), (690, 335),
       (790, 362), (890, 390), (905, 520), (1020, 560)]
riv = []
for s in range(0, 12, 3):
    p0, p1, p2, p3 = RIV[s:s + 4]
    for k in range(0, 21):
        t = k / 20.0
        u = 1 - t
        riv.append(tuple(u * u * u * p0[j] + 3 * u * u * t * p1[j] + 3 * u * t * t * p2[j] + t * t * t * p3[j] for j in (0, 1)))
clean = [riv[0]]
for p in riv[1:]:
    if math.dist(p, clean[-1]) > 4:
        clean.append(p)
for i in range(len(clean) - 1):
    p1, p2 = clean[i], clean[i + 1]
    if not (inside(*p1, -30) or inside(*p2, -30)):
        continue
    segment('Nehir_Yosun_%02d' % i, PLANE, p1, p2, 84 * S, 1, 1.0, M['yosun'], collide=False, folder='Bolgeler/SigNehir', extra=1.25)
    segment('Nehir_SigSu_%02d' % i, PLANE, p1, p2, 66 * S, 1, 2.0, M['sig'], collide=False, folder='Bolgeler/SigNehir', extra=1.25)

def near_river(px, py, d):
    return any(math.dist((px, py), p) < d for p in clean)

# ---------- deep water: Nilufer Golu (NE) and Batik Kutuk havuzu (S) ----------
F = 'Bolgeler/NiluferGolu'
ellipse_disc('NiluferGolu_Kenar', 805, 168, 128, 90, 2.5, 10, M['yosun'], folder=F)
ellipse_disc('NiluferGolu_Su', 805, 168, 118, 80, 3.0, 10, M['derin'], folder=F)
ellipse_disc('NiluferGolu_Engel', 805, 168, 114, 76, 300, 300, None, True, F, hidden=True)
ellipse_disc('KanatAdasi', 805, 168, 26, 16, 12, 20, M['kum'], folder=F)
mesh('KanatAdasi_Sandik', CUBE, W(805, 166, 50), (0.9, 1.3, 0.8), mat=M['sandik'], collide=False, folder=F)
for i, (x, y) in enumerate([(716, 212), (736, 222), (758, 228), (782, 231), (806, 233), (830, 230), (852, 224), (872, 214), (890, 202), (760, 150), (870, 150)]):
    ellipse_disc('Nilufer_%02d' % i, x, y - 4, 8, 8, 4.0, 2, M['nilufer'], folder=F)

F = 'Bolgeler/BatikKutuk'
ellipse_disc('Havuz_Kenar', 488, 588, 102, 62, 2.5, 10, M['yosun'], folder=F)
ellipse_disc('Havuz_Su', 488, 588, 94, 55, 3.0, 10, M['derin'], folder=F)
ellipse_disc('Havuz_Engel_Kuzey', 488, 553, 86, 22, 300, 300, None, True, F, hidden=True)
ellipse_disc('Havuz_Engel_Guney', 488, 623, 82, 22, 300, 300, None, True, F, hidden=True)
segment('Kutuk_Kopru', CUBE, (382, 590), (596, 586), 480, 40, 20, M['odun'], collide=True, folder=F)

# ---------- Kuru Agac (N landmark) ----------
F = 'Bolgeler/KuruAgac'
mesh('KuruAgac_Govde', CYL, W(500, 150, 300), (10.5, 10.5, 6), mat=M['odun'], folder=F)
for i, d in enumerate((0, 50, 110, 170, 220, 280, 330)):
    r = math.radians(d)
    p1 = (500 + math.cos(r) * 18, 150 + math.sin(r) * 13)
    p2 = (500 + math.cos(r) * 62, 150 + math.sin(r) * 44)
    segment('KuruAgac_Kok_%d' % i, CUBE, p1, p2, 140, 70, 35, M['kok'], folder=F)

# ---------- mud + roots (SW) ----------
F = 'Bolgeler/KokBatakligi'
for i, (x, y, rx, ry) in enumerate([(150, 520, 62, 30), (250, 595, 50, 24), (120, 600, 40, 18), (300, 500, 30, 15)]):
    ellipse_disc('Camur_%d' % i, x, y, rx, ry, 1.5, 3, M['camur'], folder=F)
for i, (x, y, w) in enumerate([(70, 470, 50), (190, 470, 44), (300, 560, 40), (160, 640, 40), (60, 560, 36), (240, 520, 30)]):
    if inside(x + w / 2, y, 20):
        segment('Kok_%d' % i, CUBE, (x, y), (x + w, y - 6), 110, 60, 30, M['kok'], folder=F)

# ---------- rocks ----------
ROCKS = [(420, 205, 12, 'KuruAgac'), (598, 195, 13, 'KuruAgac'), (700, 520, 18, 'CakilYatagi'), (722, 542, 7, 'CakilYatagi'),
         (760, 600, 20, 'CakilYatagi'), (845, 560, 14, 'CakilYatagi'), (660, 612, 10, 'CakilYatagi'), (860, 600, 11, 'CakilYatagi'),
         (355, 330, 9, 'BaslangicKumsali'), (640, 320, 10, 'BaslangicKumsali'), (110, 380, 14, 'SazlikLabirenti'),
         (900, 300, 12, 'NiluferGolu'), (580, 90, 10, 'KuruAgac')]
for i, (x, y, r, z) in enumerate(ROCKS):
    if not inside(x, y, r + 10):
        log('skip rock outside ground', x, y)
        continue
    mesh('Kaya_%02d' % i, SPH, W(x, y, 0), (r * 2 * 0.72 * S / 100, r * 2 * S / 100, r * 0.9 * S / 100),
         yaw=random.uniform(0, 360), mat=M['kaya'], folder='Bolgeler/' + z)

# ---------- reeds (visual only, no collision) ----------
def reed_cluster(name, x, y, folder):
    for k in range(3):
        ox, oy = random.uniform(-6, 6), random.uniform(-6, 6)
        h = random.uniform(1.8, 2.8)
        mesh('%s_Sap%d' % (name, k), CYL, W(x + ox, y + oy, h * 50), (0.14, 0.14, h), mat=M['saz'], collide=False, folder=folder)
        if k != 1:
            mesh('%s_Uc%d' % (name, k), SPH, W(x + ox, y + oy, h * 100 - 15), (0.16, 0.16, 0.45), mat=M['saz_uc'], collide=False, folder=folder)

n = 0
for _ in range(400):
    if n >= 60:
        break
    x, y = random.uniform(60, 290), random.uniform(70, 250)
    if inside(x, y, 20) and not near_river(x, y, 46):
        reed_cluster('Saz_Labirent_%02d' % n, x, y, 'Bolgeler/SazlikLabirenti')
        n += 1
edge = perimeter(-28, 4)
for i, (x, y) in enumerate(edge):
    if random.random() < 0.6 and not near_river(x, y, 40):
        reed_cluster('Saz_Kenar_%02d' % i, x + random.uniform(-8, 8), y + random.uniform(-8, 8), 'Sinir/Sazlik')

# ---------- map objects (placeholders, gameplay not implemented yet) ----------
F = 'HaritaNesneleri'
for i, (x, y) in enumerate([(230, 185), (150, 240), (125, 560), (650, 285), (870, 470), (380, 120), (300, 630), (900, 520)]):
    if inside(x, y, 15):
        segment('LarvaKutugu_%d' % i, CUBE, (x - 11, y), (x + 11, y), 220, 90, 45, M['odun'], folder=F + '/LarvaKutugu')
for i, (x, y) in enumerate([(85, 320), (905, 250), (560, 655)]):
    if inside(x, y, 15):
        ellipse_disc('YumurtaYuvasi_%d' % i, x, y, 12, 12, 2, 4, M['yosun'], folder=F + '/YumurtaYuvasi')
        for k, (ox, oy) in enumerate(((-4, 2), (4, 2), (0, -4))):
            mesh('YumurtaYuvasi_%d_Yumurta%d' % (i, k), SPH, W(x + ox, y + oy, 40), (0.7, 0.7, 0.85), mat=M['yumurta'], collide=False, folder=F + '/YumurtaYuvasi')
for i, (x, y) in enumerate([(255, 400), (705, 285), (640, 520)]):
    mesh('KaynakTasi_%d' % i, CUBE, W(x, y, 110), (1.2, 1.2, 2.2), yaw=20, mat=M['kaya'], folder=F + '/KaynakTasi')
    mesh('KaynakTasi_%d_Isik' % i, SPH, W(x, y, 250), (0.7, 0.7, 0.7), mat=M['kaynak'], collide=False, folder=F + '/KaynakTasi')
    pl = eas.spawn_actor_from_class(unreal.PointLight, W(x, y, 300))
    pl.set_actor_label('KaynakTasi_%d_Lamba' % i)
    pl.point_light_component.set_editor_property('light_color', unreal.Color(r=127, g=224, b=208, a=255))
    pl.point_light_component.set_editor_property('intensity', 8000.0)
    pl.point_light_component.set_editor_property('attenuation_radius', 900.0)
    pl.set_folder_path(F + '/KaynakTasi')

# ---------- gameplay actors ----------
ps = eas.spawn_actor_from_class(unreal.PlayerStart, W(500, 330, 120))
ps.set_folder_path('Oynanis')

nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 0))
nav.set_actor_label('NavMesh_Siniri')
nav.set_actor_scale3d(unreal.Vector(B * 2 * S / 200 + 2, A * 2 * S / 200 + 2, 6))
nav.set_folder_path('Oynanis')

def setp(obj, names, value):
    for nme in names:
        try:
            obj.set_editor_property(nme, value)
            return True
        except Exception:
            pass
    log('could not set', names)
    return False

world = unreal.EditorLevelLibrary.get_editor_world()
gm = unreal.load_class(None, '/Game/Axolotl/Playable/BP_AxolotlGameMode.BP_AxolotlGameMode_C')
if gm:
    setp(world.get_world_settings(), ['default_game_mode'], gm)
else:
    log('BP_AxolotlGameMode not found, game mode override left empty')

if hasattr(unreal, 'EnemyEncounter'):
    enc = eas.spawn_actor_from_class(unreal.EnemyEncounter, W(500, 340, 100))
    enc.set_actor_label('Golet_Karsilasmasi')
    enc.set_folder_path('Oynanis')
    enemy = '/Game/Developers/BeyzaNurKisliağıl/BeyzaBlueprints/Enemy/BP_EnemyCharacter.BP_EnemyCharacter_C'
    health = '/Game/Developers/BeyzaNurKisliağıl/BeyzaBlueprints/Enemy/BPC_Health.BPC_Health_C'
    for prop, path in (('enemy_class', enemy), ('health_class', health)):
        cls = unreal.load_class(None, path)
        if not (cls and setp(enc, [prop], cls)):
            setp(enc, [prop], unreal.SoftClassPath(path))
    setp(enc, ['prototype_auto_attack', 'b_prototype_auto_attack'], True)
    setp(enc, ['provide_prototype_limb_manager', 'b_provide_prototype_limb_manager'], True)
    setp(enc, ['allow_direct_arena_movement', 'b_allow_direct_arena_movement'], True)
    enc.set_editor_property('spawn_max_distance', 3600.0)
    log('encounter enemy_class =', enc.get_editor_property('enemy_class'))
else:
    log('EnemyEncounter class not available')

def region_of(x, y):
    if x < 330 and y < 300: return 'SazlikLabirenti'
    if x > 660 and y < 300: return 'NiluferGolu'
    if x < 330 and y > 420: return 'KokBatakligi'
    if x > 660 and y > 420: return 'CakilYatagi'
    if y < 200: return 'KuruAgac'
    if y > 520: return 'BatikKutuk'
    return 'Kenar'

if hasattr(unreal, 'PondSpawnPoint'):
    def place_spawn_point(x, y, route, label):
        point = eas.spawn_actor_from_class(unreal.PondSpawnPoint, W(x, y, 60))
        point.set_actor_label(label)
        point.set_folder_path('Oynanis/DogmaNoktalari')
        point.set_editor_property('route', route)
        point.set_editor_property('region', region_of(x, y))
        point.set_editor_property('escape_anchor', True)
        point.set_editor_property('allow_ground_escape', True)

    ring = perimeter(-70, 3)
    placed = 0
    for i in range(0, len(ring), max(1, len(ring) // 18)):
        x, y = ring[i]
        if (abs(x - 805) < 140 and abs(y - 168) < 100) or (abs(x - 488) < 110 and abs(y - 588) < 70):
            continue
        place_spawn_point(x, y, 'Rota_%02d' % placed, 'DogmaNoktasi_%s_%02d' % (region_of(x, y), placed))
        placed += 1
    # Shore points are too far from the riverbed to supply groups during play there.
    for y in range(90, 591, 100):
        for x in range(100, 901, 100):
            if not inside(x, y, 30):
                continue
            if ((x - 805) / 128) ** 2 + ((y - 168) / 90) ** 2 <= 1:
                continue
            if ((x - 488) / 102) ** 2 + ((y - 588) / 62) ** 2 <= 1:
                continue
            route = 'Nehir_%d_%d' % (x, y)
            place_spawn_point(x, y, route, 'DogmaNoktasi_' + route)
            placed += 1
    log('spawn points', placed)
else:
    log('PondSpawnPoint class not available')

if hasattr(unreal, 'ErashuLiveUI'):
    ui = eas.spawn_actor_from_class(unreal.ErashuLiveUI, unreal.Vector(0, 0, 0))
    ui.set_folder_path('Oynanis')
else:
    log('ErashuLiveUI class not available')

# ---------- lighting ----------
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 2000), unreal.Rotator(roll=0, pitch=-52, yaw=35))
sun.set_actor_label('Gunes')
try:
    sun.light_component.set_editor_property('atmosphere_sun_light', True)
except Exception as e:
    log('sun', e)
sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 1500))
try:
    sky.light_component.set_editor_property('real_time_capture', True)
except Exception as e:
    log('skylight', e)
eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -200))
for a in (sun, sky, fog):
    a.set_folder_path('Isik')

if not les.save_current_level():
    raise RuntimeError('[SWAMP] save_current_level failed')
log('saved', MAP, 'actors by folder:', counts)
log('DONE')
