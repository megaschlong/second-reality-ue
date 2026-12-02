"""
Run via UnrealEditor-Cmd to create and save all 5 native UE 5.8 Materials
and the startup /Game/Maps/SecondReality level.
"""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
AT  = unreal.AssetToolsHelpers.get_asset_tools()

EAL.make_directory("/Game/Materials")
EAL.make_directory("/Game/Maps")


def create_or_open_material(name):
    path = f"/Game/Materials/{name}"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    mat = AT.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    return mat


def make_scalar_param(mat, name, default_val, x, y):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", float(default_val))
    return node


def make_vector_param(mat, name, rgba, x, y):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", unreal.LinearColor(rgba[0], rgba[1], rgba[2], rgba[3]))
    return node


def make_tex_obj_param(mat, name, x, y):
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, x, y)
    node.set_editor_property("parameter_name", name)
    default_tex = unreal.load_asset("/Engine/EngineResources/DefaultTexture")
    if default_tex:
        node.set_editor_property("texture", default_tex)
    return node


# ---------------------------------------------------------------------------
# 1. M_SR_LitPBR (U2A spaceships, U2E 57-object 3D City, Comanche 3D Terrain)
# ---------------------------------------------------------------------------
print("Creating M_SR_LitPBR...")
m_pbr = create_or_open_material("M_SR_LitPBR")
m_pbr.set_editor_property("two_sided", True)

vc = MEL.create_material_expression(m_pbr, unreal.MaterialExpressionVertexColor, -500, -100)
tint = make_vector_param(m_pbr, "TintColor", (1.0, 1.0, 1.0, 1.0), -500, -300)
mul_base = MEL.create_material_expression(m_pbr, unreal.MaterialExpressionMultiply, -250, -150)
MEL.connect_material_expressions(vc, "", mul_base, "A")
MEL.connect_material_expressions(tint, "", mul_base, "B")
MEL.connect_material_property(mul_base, "", unreal.MaterialProperty.MP_BASE_COLOR)

met = make_scalar_param(m_pbr, "Metallic", 0.42, -300, 40)
rgh = make_scalar_param(m_pbr, "Roughness", 0.34, -300, 140)
MEL.connect_material_property(met, "", unreal.MaterialProperty.MP_METALLIC)
MEL.connect_material_property(rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

em_boost = make_scalar_param(m_pbr, "EmissiveBoost", 0.30, -500, 260)
mul_em = MEL.create_material_expression(m_pbr, unreal.MaterialExpressionMultiply, -250, 220)
MEL.connect_material_expressions(mul_base, "", mul_em, "A")
MEL.connect_material_expressions(em_boost, "", mul_em, "B")
MEL.connect_material_property(mul_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

MEL.recompile_material(m_pbr)
EAL.save_asset("/Game/Materials/M_SR_LitPBR")


# ---------------------------------------------------------------------------
# 2. M_SR_GlenzCrystal (Additive Semi-Transparent Richly Colored Glenz Vectors!)
# ---------------------------------------------------------------------------
print("Creating M_SR_GlenzCrystal...")
m_glenz = create_or_open_material("M_SR_GlenzCrystal")
m_glenz.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
m_glenz.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m_glenz.set_editor_property("two_sided", True)

g_vc = MEL.create_material_expression(m_glenz, unreal.MaterialExpressionVertexColor, -700, -180)
g_tint = make_vector_param(m_glenz, "TintColor", (1.0, 1.0, 1.0, 1.0), -700, 0)
g_em = make_scalar_param(m_glenz, "EmissiveBoost", 0.58, -700, 180)
g_fres = MEL.create_material_expression(m_glenz, unreal.MaterialExpressionFresnel, -700, 320)
g_fres.set_editor_property("exponent", 2.4)
g_fres.set_editor_property("base_reflect_fraction", 0.08)
g_nrm = MEL.create_material_expression(m_glenz, unreal.MaterialExpressionPixelNormalWS, -700, 480)

g_custom = MEL.create_material_expression(m_glenz, unreal.MaterialExpressionCustom, -300, 40)
g_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
g_custom.set_editor_property("code", """
// Crisp per-facet directional shading + saturated glass rim so front & back faces of both shapes
// stay deeply jewel-colored, semi-transparent, and ADD cleanly into electric violet/cyan/orchid when overlapping!
float3 n = normalize(Nrm);
float ndl1 = abs(dot(n, normalize(float3(-0.45, -0.35, 0.82))));
float ndl2 = abs(dot(n, normalize(float3( 0.55,  0.48, 0.68))));
float facetShade = 0.16 + 0.68 * pow(ndl1, 1.55) + 0.22 * pow(ndl2, 2.2);
float3 richCol = pow(saturate(VC * Tint.rgb), 1.35);
float3 rim = richCol * pow(saturate(Fres), 2.2) * 0.72;
return (richCol * facetShade + rim) * Boost;
""")
g_inputs = []
for nm in ("VC", "Tint", "Boost", "Fres", "Nrm"):
    inp = unreal.CustomInput()
    inp.set_editor_property("input_name", nm)
    g_inputs.append(inp)
g_custom.set_editor_property("inputs", g_inputs)

MEL.connect_material_expressions(g_vc, "", g_custom, "VC")
MEL.connect_material_expressions(g_tint, "", g_custom, "Tint")
MEL.connect_material_expressions(g_em, "", g_custom, "Boost")
MEL.connect_material_expressions(g_fres, "", g_custom, "Fres")
MEL.connect_material_expressions(g_nrm, "", g_custom, "Nrm")

MEL.connect_material_property(g_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

MEL.recompile_material(m_glenz)
EAL.save_asset("/Game/Materials/M_SR_GlenzCrystal")


# ---------------------------------------------------------------------------
# 3. M_SR_InstancedOrb (Tunneli, Dots, Starfield - PerInstanceCustomData!)
# ---------------------------------------------------------------------------
print("Creating M_SR_InstancedOrb...")
m_orb = create_or_open_material("M_SR_InstancedOrb")
m_orb.set_editor_property("used_with_instanced_static_meshes", True)

cd0 = MEL.create_material_expression(m_orb, unreal.MaterialExpressionPerInstanceCustomData, -650, -180)
cd0.set_editor_property("data_index", 0)
cd0.set_editor_property("const_default_value", 0.5)

cd1 = MEL.create_material_expression(m_orb, unreal.MaterialExpressionPerInstanceCustomData, -650, -60)
cd1.set_editor_property("data_index", 1)
cd1.set_editor_property("const_default_value", 0.8)

cd2 = MEL.create_material_expression(m_orb, unreal.MaterialExpressionPerInstanceCustomData, -650, 60)
cd2.set_editor_property("data_index", 2)
cd2.set_editor_property("const_default_value", 1.0)

cd3 = MEL.create_material_expression(m_orb, unreal.MaterialExpressionPerInstanceCustomData, -650, 180)
cd3.set_editor_property("data_index", 3)
cd3.set_editor_property("const_default_value", 1.8)

o_custom = MEL.create_material_expression(m_orb, unreal.MaterialExpressionCustom, -350, 0)
o_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
o_custom.set_editor_property("code", "return float3(R, G, B) * E;")
o_inputs = []
for nm in ("R", "G", "B", "E"):
    inp = unreal.CustomInput()
    inp.set_editor_property("input_name", nm)
    o_inputs.append(inp)
o_custom.set_editor_property("inputs", o_inputs)

MEL.connect_material_expressions(cd0, "", o_custom, "R")
MEL.connect_material_expressions(cd1, "", o_custom, "G")
MEL.connect_material_expressions(cd2, "", o_custom, "B")
MEL.connect_material_expressions(cd3, "", o_custom, "E")

o_base = MEL.create_material_expression(m_orb, unreal.MaterialExpressionCustom, -350, -220)
o_base.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
o_base.set_editor_property("code", "return float3(R, G, B);")
ob_inputs = []
for nm in ("R", "G", "B"):
    inp = unreal.CustomInput()
    inp.set_editor_property("input_name", nm)
    ob_inputs.append(inp)
o_base.set_editor_property("inputs", ob_inputs)
MEL.connect_material_expressions(cd0, "", o_base, "R")
MEL.connect_material_expressions(cd1, "", o_base, "G")
MEL.connect_material_expressions(cd2, "", o_base, "B")

o_met = MEL.create_material_expression(m_orb, unreal.MaterialExpressionConstant, -300, 180)
o_met.set_editor_property("r", 0.72)
o_rgh = MEL.create_material_expression(m_orb, unreal.MaterialExpressionConstant, -300, 260)
o_rgh.set_editor_property("r", 0.14)

MEL.connect_material_property(o_base, "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(o_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.connect_material_property(o_met, "", unreal.MaterialProperty.MP_METALLIC)
MEL.connect_material_property(o_rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

MEL.recompile_material(m_orb)
EAL.save_asset("/Game/Materials/M_SR_InstancedOrb")


# ---------------------------------------------------------------------------
# 4. M_SR_PlasmaCube (Authentic PLZPART/PLZFILL.C Per-Face Dominant Plasma!)
# ---------------------------------------------------------------------------
print("Creating M_SR_PlasmaCube...")
m_pcube = create_or_open_material("M_SR_PlasmaCube")
m_pcube.set_editor_property("two_sided", False)

pc_uv = MEL.create_material_expression(m_pcube, unreal.MaterialExpressionTextureCoordinate, -650, -240)
pc_vc = MEL.create_material_expression(m_pcube, unreal.MaterialExpressionVertexColor, -650, -120)
pc_t = make_scalar_param(m_pcube, "Time", 0.0, -650, 0)
pc_b = make_scalar_param(m_pcube, "Bass", 0.0, -650, 120)
pc_p = make_scalar_param(m_pcube, "PalettePhase", 0.0, -650, 240)

pc_custom = MEL.create_material_expression(m_pcube, unreal.MaterialExpressionCustom, -320, 0)
pc_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
pc_custom.set_editor_property("code", """
// Authentic PLZPART/PLZFILL.C swirling plasma texture with ZERO edge border frame
// and exact per-face-pair dominant color ramps (selected by VertexColor R/G/B)!
float2 p = UV * 2.0 - 1.0;
float faceShift = VC.r * 0.0 + VC.g * 1.9 + VC.b * 3.7;
float v = sin(p.x * 3.8 + Time * 1.7 + faceShift);
v += sin(p.y * 4.4 - Time * 1.4 - faceShift * 0.7);
v += sin((p.x + p.y) * 3.4 + Time * 1.15);
float cx = p.x + 0.52 * sin(Time * 0.85 + faceShift);
float cy = p.y + 0.52 * cos(Time * 1.10 - faceShift);
v += sin(sqrt(cx * cx + cy * cy + 0.06) * 8.2 - Time * 2.8);
float u = saturate(v * 0.25 + 0.5);
// Deepen valleys to rich black/shadow like original 64-entry VGA ramps
float t = pow(u, 1.25);

// Pair 0 (VC.r): must-sini-valk — Black -> Deep Cobalt Blue -> Electric Ice-White
float3 colBlue = (t < 0.5)
    ? lerp(float3(0.002, 0.004, 0.012), float3(0.015, 0.075, 0.92), t * 2.0)
    : lerp(float3(0.015, 0.075, 0.92),  float3(0.82,  0.92,  1.00), (t - 0.5) * 2.0);

// Pair 1 (VC.g): must-pun-kelt — Black -> Deep Crimson Red -> Blazing Gold-Orange
float3 colFire = (t < 0.5)
    ? lerp(float3(0.010, 0.002, 0.002), float3(0.92, 0.035, 0.008), t * 2.0)
    : lerp(float3(0.92,  0.035, 0.008), float3(1.00, 0.78,  0.035), (t - 0.5) * 2.0);

// Pair 2 (VC.b): must-orans-viol — Black -> Deep Plum-Violet -> Vibrant Emerald-Teal
float3 colPlum = (t < 0.5)
    ? lerp(float3(0.008, 0.002, 0.010), float3(0.38, 0.018, 0.28), t * 2.0)
    : lerp(float3(0.38,  0.018, 0.28),  float3(0.04, 0.88,  0.26), (t - 0.5) * 2.0);

float3 col = colBlue * VC.r + colFire * VC.g + colPlum * VC.b;
return col * (0.95 + Bass * 0.25);
""")
pc_inputs = []
for nm in ("UV", "VC", "Time", "Bass", "PalettePhase"):
    inp = unreal.CustomInput()
    inp.set_editor_property("input_name", nm)
    pc_inputs.append(inp)
pc_custom.set_editor_property("inputs", pc_inputs)

MEL.connect_material_expressions(pc_uv, "", pc_custom, "UV")
MEL.connect_material_expressions(pc_vc, "", pc_custom, "VC")
MEL.connect_material_expressions(pc_t, "", pc_custom, "Time")
MEL.connect_material_expressions(pc_b, "", pc_custom, "Bass")
MEL.connect_material_expressions(pc_p, "", pc_custom, "PalettePhase")

# Subtle emissive scale (0.38) so PBR directional face shading (PLZPART shadepal) clearly distinguishes tumbling faces!
pc_em_scale = MEL.create_material_expression(m_pcube, unreal.MaterialExpressionConstant, -300, 120)
pc_em_scale.set_editor_property("r", 0.38)
pc_em_mul = MEL.create_material_expression(m_pcube, unreal.MaterialExpressionMultiply, -150, 90)
MEL.connect_material_expressions(pc_custom, "", pc_em_mul, "A")
MEL.connect_material_expressions(pc_em_scale, "", pc_em_mul, "B")

pc_met = MEL.create_material_expression(m_pcube, unreal.MaterialExpressionConstant, -300, 220)
pc_met.set_editor_property("r", 0.08)
pc_rgh = MEL.create_material_expression(m_pcube, unreal.MaterialExpressionConstant, -300, 300)
pc_rgh.set_editor_property("r", 0.42)

MEL.connect_material_property(pc_custom, "", unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(pc_em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.connect_material_property(pc_met, "", unreal.MaterialProperty.MP_METALLIC)
MEL.connect_material_property(pc_rgh, "", unreal.MaterialProperty.MP_ROUGHNESS)

MEL.recompile_material(m_pcube)
EAL.save_asset("/Game/Materials/M_SR_PlasmaCube")


# ---------------------------------------------------------------------------
# 5. M_SR_ScreenFX (Master 4K GPU Demoscene Shader Suite!)
# ---------------------------------------------------------------------------
print("Creating M_SR_ScreenFX...")
m_fx = create_or_open_material("M_SR_ScreenFX")
m_fx.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m_fx.set_editor_property("two_sided", True)

fx_uv = MEL.create_material_expression(m_fx, unreal.MaterialExpressionTextureCoordinate, -800, -420)
fx_mtex = make_tex_obj_param(m_fx, "MainTex", -800, -300)
fx_atex = make_tex_obj_param(m_fx, "AuxTex", -800, -160)
fx_atex2 = make_tex_obj_param(m_fx, "AuxTex2", -800, -90)
fx_mode = make_scalar_param(m_fx, "Mode", 0.0, -800, -20)
fx_time = make_scalar_param(m_fx, "Time", 0.0, -800, 70)
fx_gtime = make_scalar_param(m_fx, "GlobalTime", 0.0, -800, 160)
fx_bass = make_scalar_param(m_fx, "Bass", 0.0, -800, 250)
fx_mid = make_scalar_param(m_fx, "Mid", 0.0, -800, 340)
fx_fade = make_scalar_param(m_fx, "Fade", 1.0, -800, 430)
fx_flash = make_scalar_param(m_fx, "Flash", 0.0, -800, 520)
fx_pa = make_vector_param(m_fx, "ParamA", (0.0, 0.0, 0.0, 0.0), -800, 620)
fx_pb = make_vector_param(m_fx, "ParamB", (0.0, 0.0, 0.0, 0.0), -800, 780)

SCREEN_FX_HLSL = r"""
float3 col = float3(0.0, 0.0, 0.0);
float m = floor(Mode + 0.5);
float aspect = 16.0 / 9.0;

// Helper hash for crisp 4K twinkling stars & noise
float2 cell;
float2 fuv;

if (m < 0.5)
{
    // MODE 0: Deep Space Starfield + optional Twilight Horizon (ParamA.x)
    float skyGlow = ParamA.x;
    float grad = pow(saturate(UV.y), 2.2);
    col = lerp(float3(0.004, 0.006, 0.018), float3(0.035, 0.065, 0.17), grad * (0.35 + skyGlow * 1.4));
    // Crisp 2-layer procedural 4K starfield
    for (int layer = 0; layer < 2; layer++)
    {
        float scale = (layer == 0) ? 72.0 : 140.0;
        float2 st = float2(UV.x * aspect, UV.y) * scale + float2(Time * (0.06 + layer * 0.04), 0.0);
        float2 id = floor(st);
        float2 fr = frac(st) - 0.5;
        float h = frac(sin(dot(id, float2(127.1 + layer * 31.7, 311.7))) * 43758.5453);
        if (h > 0.965)
        {
            float2 jitter = float2(frac(h * 17.3) - 0.5, frac(h * 29.1) - 0.5) * 0.55;
            float d = length(fr - jitter);
            float tw = 0.6 + 0.4 * sin(Time * (2.5 + frac(h * 11.0) * 4.0) + h * 100.0);
            float star = smoothstep(0.16, 0.01, d) * tw;
            col += star * lerp(float3(0.75, 0.88, 1.0), float3(1.0, 0.92, 0.78), frac(h * 43.0)) * (layer == 0 ? 1.25 : 0.75);
        }
    }
}
else if (m < 1.5)
{
    // MODE 1: Alku Scrolling Twilight Horizon & Seamless U2A Canyon Backdrop (alku_horizon.png)
    // Low-res 1993 pixel-art landmass (640x152, alpha=0) + crisp 4K high-res multi-layer stars in sky (alpha=1)!
    float yTop = ParamA.y;
    float yBot = ParamA.z;
    if (UV.y >= yTop && UV.y <= yBot)
    {
        float ny = (UV.y - yTop) / max(0.001, (yBot - yTop));
        // Panorama spans 2x viewport width: scrollX = 0.0 (left half) -> 0.50 (right half = U2A!)
        float2 suv = float2(saturate(UV.x * 0.50 + ParamA.x), ny);
        float2 pixUV = (floor(min(suv, 0.99999) * float2(640.0, 152.0)) + 0.5) / float2(640.0, 152.0);
        float4 hor = Texture2DSampleLevel(MainTex, MainTexSampler, pixUV, 0.0);
        col = hor.rgb;
        float skyMask = step(0.5, hor.a);
        // High-res 4K circular multi-layer starfield locked 1:1 to panorama suv, occluded strictly behind 1993 mountains!
        if (skyMask > 0.5)
        {
            float2 starPos = float2(suv.x * (2.0 * aspect / max(0.001, (yBot - yTop))), ny);
            float horizonFade = smoothstep(0.76, 0.42, ny);
            for (int layer = 0; layer < 3; layer++)
            {
                float scale = (layer == 0) ? 54.0 : ((layer == 1) ? 102.0 : 172.0);
                float thresh = (layer == 0) ? 0.987 : ((layer == 1) ? 0.980 : 0.976);
                float2 st = starPos * scale;
                float2 id = floor(st);
                float2 fr = frac(st) - 0.5;
                float h = frac(sin(dot(id, float2(127.1 + layer * 41.3, 311.7 + layer * 19.9))) * 43758.5453);
                if (h > thresh)
                {
                    float h2 = frac(h * 173.7 + 0.31);
                    float h3 = frac(h * 419.3 + 0.73);
                    float2 jitter = (float2(h2, h3) - 0.5) * 0.64;
                    float d = length(fr - jitter);
                    float radOut = (layer == 0) ? 0.145 : ((layer == 1) ? 0.155 : 0.175);
                    float radIn  = (layer == 0) ? 0.020 : 0.015;
                    float tw = 0.68 + 0.32 * sin(GlobalTime * (1.8 + h2 * 3.6) + h3 * 62.83);
                    float mag = (layer == 0) ? (0.58 + 0.48 * h3) : ((layer == 1) ? (0.28 + 0.36 * h3) : (0.10 + 0.22 * h3));
                    float3 starTint = lerp(float3(0.72, 0.84, 1.0), float3(1.0, 0.94, 0.84), frac(h * 97.1));
                    col += smoothstep(radOut, radIn, d) * tw * mag * horizonFade * starTint;
                }
            }
        }
        // Soft letterbox edge feather
        float edge = smoothstep(0.0, 0.018, ny) * smoothstep(1.0, 0.982, ny);
        col *= edge;
    }
}
else if (m < 2.5)
{
    // MODE 2: PAM - Authentic Future Crew Horizon-Growing Praxis Explosion!
    // Renders the visible twilight mountain horizon underneath while a molten core erupts
    // at a distant point above the valley and a horizontal edge-on blue-silver plasma shockwave
    // ring rushes straight toward the camera until it engulfs & whites out the entire screen!
    float prog = saturate(ParamA.x);
    float yTop = ParamA.y;
    float yBot = ParamA.z;
    float scrollX = ParamB.x; // 0.50 = exact right-half U2A canyon match!

    if (UV.y >= yTop && UV.y <= yBot)
    {
        float ny = (UV.y - yTop) / max(0.001, (yBot - yTop));
        float2 suv = float2(saturate(UV.x * 0.50 + scrollX), ny);
        float2 pixUV = (floor(min(suv, 0.99999) * float2(640.0, 152.0)) + 0.5) / float2(640.0, 152.0);
        float4 hor = Texture2DSampleLevel(MainTex, MainTexSampler, pixUV, 0.0);
        float3 bg = hor.rgb;
        float skyMask = step(0.5, hor.a);
        if (skyMask > 0.5)
        {
            float2 starPos = float2(suv.x * (2.0 * aspect / max(0.001, (yBot - yTop))), ny);
            float horizonFade = smoothstep(0.76, 0.42, ny);
            for (int layer = 0; layer < 3; layer++)
            {
                float scale = (layer == 0) ? 54.0 : ((layer == 1) ? 102.0 : 172.0);
                float thresh = (layer == 0) ? 0.987 : ((layer == 1) ? 0.980 : 0.976);
                float2 st = starPos * scale;
                float2 id = floor(st);
                float2 fr = frac(st) - 0.5;
                float h = frac(sin(dot(id, float2(127.1 + layer * 41.3, 311.7 + layer * 19.9))) * 43758.5453);
                if (h > thresh)
                {
                    float h2 = frac(h * 173.7 + 0.31);
                    float h3 = frac(h * 419.3 + 0.73);
                    float2 jitter = (float2(h2, h3) - 0.5) * 0.64;
                    float d = length(fr - jitter);
                    float radOut = (layer == 0) ? 0.145 : ((layer == 1) ? 0.155 : 0.175);
                    float radIn  = (layer == 0) ? 0.020 : 0.015;
                    float tw = 0.68 + 0.32 * sin(GlobalTime * (1.8 + h2 * 3.6) + h3 * 62.83);
                    float mag = (layer == 0) ? (0.58 + 0.48 * h3) : ((layer == 1) ? (0.28 + 0.36 * h3) : (0.10 + 0.22 * h3));
                    float3 starTint = lerp(float3(0.72, 0.84, 1.0), float3(1.0, 0.94, 0.84), frac(h * 97.1));
                    bg += smoothstep(radOut, radIn, d) * tw * mag * horizonFade * starTint;
                }
            }
        }

        // Explosion epicenter right above the distant central valley (matching PAM/OUT.ANI!)
        float2 epic = float2(0.50, 0.49);
        float2 d = (float2(UV.x, ny) - epic) * float2(aspect, 1.0);
        float r = length(d);
        float ang = atan2(d.y, d.x);

        // 1. Molten fiery orange-gold sphere at the distant detonation point
        // Starts tiny at prog=0, blooms into glowing fireball, then recedes slightly as shockwave passes!
        float coreRad = lerp(0.018, 0.115, smoothstep(0.0, 0.32, prog)) * (1.0 - 0.35 * smoothstep(0.65, 1.0, prog));
        float fireTurb = sin(d.x * 48.0 + Time * 9.0) * cos(d.y * 48.0 - Time * 7.5) * 0.5
                       + sin(r * 65.0 - Time * 14.0 + ang * 5.0) * 0.35;
        float coreMask = smoothstep(coreRad * 1.45, coreRad * 0.25, r);
        float coreHot = exp(-pow(r / max(0.012, coreRad * 0.65), 2.0));
        float3 coreCol = lerp(float3(0.95, 0.24, 0.03), float3(1.15, 0.72, 0.22), saturate(0.55 + fireTurb * 0.55));
        coreCol = lerp(coreCol, float3(1.85, 1.55, 1.10), coreHot);

        // 2. Iconic horizontal edge-on blue-silver turbulent Praxis shockwave torus rushing toward camera!
        // Width expands rapidly past screen edges; vertical thickness swells exponentially as wave approaches camera!
        float waveZ = pow(prog, 1.65);
        float ringHalfW = 0.05 + pow(prog, 0.78) * 2.45;
        float ringHalfH = 0.012 + pow(prog, 2.35) * 0.62;
        float2 rn = float2(d.x / max(0.01, ringHalfW), d.y / max(0.008, ringHalfH));
        float ellip = length(rn);

        // Multi-octave smoky turbulent plasma billow inside the approaching wave band
        float wNoise = sin(d.x * 16.0 - Time * 4.5 + sin(d.y * 22.0)) * 0.40
                     + cos(d.x * 31.0 + d.y * 19.0 - Time * 6.5) * 0.30
                     + sin((d.x - d.y * 1.4) * 54.0 + Time * 10.0) * 0.20
                     + cos(r * 28.0 - Time * 12.0) * 0.15;
        float billow = saturate(0.55 + 0.55 * wNoise);

        // Crisp glowing outer edge + swirling cloudy interior of the Praxis ring
        float ringBody = smoothstep(1.12, 0.55, ellip) * (0.42 + 0.58 * billow);
        float ringEdge = exp(-pow((abs(rn.y) - 0.82) * 5.5, 2.0)) * smoothstep(1.08, 0.75, abs(rn.x));
        float ringAlpha = saturate((ringBody * 0.85 + ringEdge * 0.65) * smoothstep(0.02, 0.12, prog));

        float3 plasmaCol = lerp(float3(0.24, 0.32, 0.58), float3(0.78, 0.88, 1.25), billow);
        plasmaCol += float3(0.45, 0.65, 1.20) * ringEdge * (0.8 + waveZ * 1.1);

        // 3. Dynamic explosion bounce light illuminating the dark mountain ridges below!
        float terrainMask = smoothstep(0.54, 0.78, ny);
        float bounceLight = (0.35 + 1.15 * waveZ) * exp(-abs(d.x) * 0.75) * terrainMask;
        float3 litBg = bg * (1.0 + bounceLight * 1.4) + float3(0.18, 0.24, 0.46) * bounceLight * 0.45;
        litBg += float3(0.32, 0.14, 0.04) * coreHot * 0.6;

        // Composite approaching shockwave & molten core over the visible mountain horizon!
        col = lerp(litBg, plasmaCol, ringAlpha * 0.88);
        col += coreCol * coreMask * (1.15 - 0.35 * waveZ);

        // Soft letterbox edge feather
        float edge = smoothstep(0.0, 0.018, ny) * smoothstep(1.0, 0.982, ny);
        col *= edge;
    }
}
else if (m < 3.5)
{
    // MODE 3: BegLogo - Native 1993 320x400 SECOND REALITY Title Artwork + 4K Metallic Shimmer!
    // Exact Mode-X 4:3 CRT framing centered inside 16:9 with seamless pure-white backdrop
    float imgAspect = 4.0 / 3.0;
    float scaleX = aspect / imgAspect;
    float2 tuv = float2((UV.x - 0.5) * scaleX + 0.5, UV.y);
    float3 bg = float3(1.0, 1.0, 1.0);
    if (tuv.x >= 0.0 && tuv.x <= 1.0 && tuv.y >= 0.0 && tuv.y <= 1.0)
    {
        float2 pixUV = (floor(min(tuv, 0.99999) * float2(320.0, 400.0)) + 0.5) / float2(320.0, 400.0);
        col = Texture2DSampleLevel(MainTex, MainTexSampler, pixUV, 0.0).rgb;
    }
    else
    {
        col = bg;
    }
    // Sweeping 4K metallic specular shimmer over the blue metallic lettering
    float sweep = exp(-pow((UV.x - UV.y * 0.45 - frac(Time * 0.16) * 2.2 + 0.6) * 12.0, 2.0));
    float blueMask = saturate((col.b - col.r) * 3.5);
    col += float3(0.35, 0.55, 0.95) * sweep * blueMask * 0.65;
    // Gentle cool cobalt edge vignette
    float vig = 1.0 - 0.18 * dot(UV - 0.5, UV - 0.5);
    col *= vig;
}
else if (m < 4.5)
{
    // MODE 4: TECHNO - Authentic Optical Interference Moire Circles (Phase 0)
    // and Multi-Plane Overlapping Interference Flower Rosette (Phase 1, exact TECHNO/KOE.C!)
    float phase = ParamA.x;
    float2 p = (UV - 0.5) * float2(aspect, 1.0);
    if (phase < 0.5)
    {
        // Phase A: Crisp dual-layer concentric circle optical moire interference (TECHNO/KOEB.ASM)
        float2 c1 = float2(sin(Time * 1.15) * 0.30, cos(Time * 0.90) * 0.22);
        float2 c2 = float2(cos(Time * 1.35 + 1.1) * 0.28, sin(Time * 1.05) * 0.24);
        // Per-scanline horizontal sine wobble on the second grating (KOEB.ASM sinuspower)
        float2 p2 = p + float2(sin(UV.y * 26.0 + Time * 4.5) * 0.045, 0.0);
        float freq = 96.0 + sin(Time * 0.75) * 18.0 + Bass * 6.0;
        float r1 = smoothstep(-0.08, 0.08, sin(length(p - c1) * freq - Time * 9.0));
        float r2 = smoothstep(-0.08, 0.08, sin(length(p2 - c2) * freq - Time * 9.0));
        float r3 = smoothstep(-0.08, 0.08, sin(length(p - c1 * 0.5) * (freq * 0.5) + Time * 5.0));
        float xor12 = abs(r1 - r2);
        float sum123 = (r1 + r2 + r3) / 3.0;
        float3 darkBg = float3(0.015, 0.012, 0.045);
        float3 palLo  = float3(0.32, 0.24, 0.52);
        float3 palHi  = lerp(float3(0.76, 0.64, 0.96), float3(0.35, 0.88, 1.18), 0.5 + 0.5 * sin(Time * 1.1 + length(p) * 2.5));
        col = lerp(darkBg, lerp(palLo, palHi, sum123), xor12 * 0.82 + sum123 * 0.28);
        col *= (1.0 + Bass * 0.42);
    }
    else
    {
        // Phase B: Expanding Flower Pattern synthesized 100% from 4 overlapping rotating
        // parallel-bar interference gratings + concentric carrier wave (TECHNO/KOE.C doit1..3!)
        float pt = max(0.0, ParamB.x);
        float bounce = abs(sin(pt * 0.85));
        float barFreq = 26.0 + bounce * 42.0 + Bass * 4.0;
        float baseRot = pt * 0.62 + sin(pt * 0.45) * 0.55;
        float2 centerShift = float2(sin(pt * 1.4), cos(pt * 1.1)) * 0.035;
        float2 q = p - centerShift;

        float hits = 0.0;
        float xorAcc = 0.0;
        for (int k = 0; k < 4; k++)
        {
            float ang = baseRot + (float)k * (3.14159265 / 4.0) + sin(pt * 0.9 + (float)k * 1.3) * 0.08;
            float s = sin(ang);
            float c = cos(ang);
            float proj = q.x * c + q.y * s;
            float radialPhase = length(q) * (14.0 + bounce * 10.0) - pt * 7.5;
            float grating = smoothstep(-0.07, 0.07, sin(proj * barFreq + radialPhase * 0.35));
            hits += grating;
            xorAcc = abs(xorAcc - grating);
        }
        float ringCarrier = smoothstep(-0.08, 0.08, sin(length(q) * (74.0 + bounce * 24.0) - pt * 11.0));
        float level = saturate((hits + ringCarrier * 0.65) / 4.65);

        // Classic Future Crew KOE.C 4-plane purple/lavender/silver interference ramp
        float3 c0 = float3(0.012, 0.010, 0.030);
        float3 c1 = float3(0.22, 0.14, 0.38);
        float3 c2 = float3(0.46, 0.30, 0.68);
        float3 c3 = float3(0.74, 0.56, 0.94);
        float3 c4 = float3(0.95, 0.88, 1.18);
        float3 palCol = (level < 0.25) ? lerp(c0, c1, level * 4.0)
                      : (level < 0.50) ? lerp(c1, c2, (level - 0.25) * 4.0)
                      : (level < 0.75) ? lerp(c2, c3, (level - 0.50) * 4.0)
                      : lerp(c3, c4, (level - 0.75) * 4.0);
        col = palCol * (0.85 + 0.35 * xorAcc) * (1.0 + Bass * 0.55);
    }
}
else if (m < 5.5)
{
    // MODE 5: PANIC - Vibrant Chromatic Optical Interference Moire Scene & Vertical Strip Collapse!
    float collapse = saturate(ParamA.x);
    float stripId = floor(UV.x * 48.0);
    float stripRand = frac(sin(stripId * 91.7) * 43758.5453);
    float drop = max(0.0, collapse * 1.55 - stripRand * 0.55);
    float sy = UV.y - drop * drop * 1.25;
    if (sy >= 0.0 && sy <= 1.0)
    {
        float2 q = (float2(UV.x, sy) - 0.5) * float2(aspect, 1.0);
        float t = Time;

        // Channel R: Counter-rotating linear + concentric circular moire interference pair
        float aR1 = t * 0.55;
        float aR2 = -t * 0.42 + 0.38;
        float gR1 = smoothstep(-0.08, 0.08, sin((q.x * cos(aR1) + q.y * sin(aR1)) * 78.0 - t * 6.5));
        float gR2 = smoothstep(-0.08, 0.08, sin(length(q - float2(sin(t * 0.9) * 0.32, cos(t * 0.7) * 0.22)) * 84.0 - t * 7.0));
        float gR3 = smoothstep(-0.08, 0.08, sin((q.x * cos(aR2) + q.y * sin(aR2)) * 66.0 + t * 5.2));
        float intR = abs(gR1 - gR2) * 0.65 + (gR1 + gR2 + gR3) * 0.16;

        // Channel G: Offset-angle linear + circular moire interference pair
        float aG1 = t * 0.48 + 1.05;
        float aG2 = -t * 0.51 + 1.48;
        float gG1 = smoothstep(-0.08, 0.08, sin((q.x * cos(aG1) + q.y * sin(aG1)) * 82.0 + t * 5.8));
        float gG2 = smoothstep(-0.08, 0.08, sin(length(q - float2(cos(t * 0.85) * 0.34, sin(t * 1.05) * 0.24)) * 80.0 - t * 6.4));
        float gG3 = smoothstep(-0.08, 0.08, sin((q.x * cos(aG2) + q.y * sin(aG2)) * 70.0 - t * 4.8));
        float intG = abs(gG1 - gG2) * 0.65 + (gG1 + gG2 + gG3) * 0.16;

        // Channel B: High-density diagonal + circular moire interference pair
        float aB1 = t * 0.62 + 2.10;
        float aB2 = -t * 0.36 + 2.52;
        float gB1 = smoothstep(-0.08, 0.08, sin((q.x * cos(aB1) + q.y * sin(aB1)) * 86.0 - t * 7.2));
        float gB2 = smoothstep(-0.08, 0.08, sin(length(q - float2(sin(t * 1.1 + 2.1) * 0.28, cos(t * 0.95) * 0.26)) * 88.0 + t * 6.0));
        float gB3 = smoothstep(-0.08, 0.08, sin((q.x * cos(aB2) + q.y * sin(aB2)) * 74.0 + t * 5.6));
        float intB = abs(gB1 - gB2) * 0.65 + (gB1 + gB2 + gB3) * 0.16;

        col = pow(saturate(float3(intR, intG, intB)), 1.15) * (1.08 + Bass * 0.42);
    }
}
else if (m < 6.5)
{
    // MODE 6: FOREST - Authentic Native 1993 320x200 HILLBACK.CLX Moonlit Cobalt-Blue Clouds + Oak Trees
    // with 4K Surface-Mapped Lavender-Silver Scroller (POS1..3.DAT UV map + exact pixel leaf occlusion)!
    float2 bgPixUV = (floor(min(UV, 0.99999) * float2(320.0, 200.0)) + 0.5) / float2(320.0, 200.0);
    float3 bg = Texture2DSampleLevel(MainTex, MainTexSampler, bgPixUV, 0.0).rgb;
    float3 uvMask = Texture2DSample(AuxTex, AuxTexSampler, UV).rgb;
    float surfMask = step(0.5, uvMask.b);
    float scrollOff = ParamA.z;
    float textU = frac(uvMask.r * (237.0 / 900.0) + scrollOff);
    float textV = saturate(uvMask.g);
    float ink = Texture2DSample(AuxTex2, AuxTex2Sampler, float2(textU, textV)).r * surfMask;

    // Exact HILLBACK.CLX +128 palette shift: moonlit blue clouds -> luminous lavender-silver / dusty-amethyst text,
    // preserving cloud lighting contours and occluded cleanly behind foreground oak branches & leaves!
    float cloudLum = saturate(bg.b * 1.45 + bg.g * 0.45);
    float3 textCol = lerp(float3(0.045, 0.025, 0.085), float3(0.76, 0.56, 0.90), pow(cloudLum, 0.85));
    col = lerp(bg, textCol * (1.06 + Bass * 0.14), ink);
}
else if (m < 7.5)
{
    // MODE 7: LENS - 4K Physically-Inspired Refracting Crystal Magnifying Sphere over Native 1993 320x200 Demon Face!
    float imgAspect = 4.0 / 3.0;
    float scaleX = aspect / imgAspect;
    float2 baseUV = float2((UV.x - 0.5) * scaleX + 0.5, UV.y);

    float2 center = float2(ParamA.x, ParamA.y);
    float rad = ParamA.z;
    float2 d = (UV - center) * float2(aspect, 1.0);
    float dist = length(d);

    // Background sample (crisp native 1993 320x200 LENSPIC.LBM)
    if (baseUV.x >= 0.0 && baseUV.x <= 1.0 && baseUV.y >= 0.0 && baseUV.y <= 1.0)
    {
        float2 pixUV = (floor(min(baseUV, 0.99999) * float2(320.0, 200.0)) + 0.5) / float2(320.0, 200.0);
        col = Texture2DSampleLevel(MainTex, MainTexSampler, pixUV, 0.0).rgb;
    }

    // Soft 4K cast shadow just outside/under the crystal sphere
    float shadowDist = length((UV - (center + float2(0.015, 0.02))) * float2(aspect, 1.0));
    if (dist >= rad && shadowDist < rad * 1.14)
    {
        col *= lerp(0.35, 1.0, smoothstep(rad * 0.98, rad * 1.14, shadowDist));
    }

    if (dist < rad)
    {
        float2 nd = d / max(0.0001, rad);
        float r2 = dot(nd, nd);
        float nz = sqrt(max(0.0, 1.0 - r2));
        // Authentic 4K spherical magnifying refraction + RGB chromatic dispersion!
        float refractMag = 0.42 + 0.48 * nz;
        float2 disp = nd * (refractMag - 1.0) * rad * float2(1.0 / aspect, 1.0);

        float2 uvR = float2(((UV.x + disp.x * 1.06) - 0.5) * scaleX + 0.5, UV.y + disp.y * 1.06);
        float2 uvG = float2(((UV.x + disp.x * 1.00) - 0.5) * scaleX + 0.5, UV.y + disp.y * 1.00);
        float2 uvB = float2(((UV.x + disp.x * 0.94) - 0.5) * scaleX + 0.5, UV.y + disp.y * 0.94);

        float2 pR = (floor(min(uvR, 0.99999) * float2(320.0, 200.0)) + 0.5) / float2(320.0, 200.0);
        float2 pG = (floor(min(uvG, 0.99999) * float2(320.0, 200.0)) + 0.5) / float2(320.0, 200.0);
        float2 pB = (floor(min(uvB, 0.99999) * float2(320.0, 200.0)) + 0.5) / float2(320.0, 200.0);

        float cr = (uvR.x >= 0.0 && uvR.x <= 1.0 && uvR.y >= 0.0 && uvR.y <= 1.0) ? Texture2DSampleLevel(MainTex, MainTexSampler, pR, 0.0).r : 0.0;
        float cg = (uvG.x >= 0.0 && uvG.x <= 1.0 && uvG.y >= 0.0 && uvG.y <= 1.0) ? Texture2DSampleLevel(MainTex, MainTexSampler, pG, 0.0).g : 0.0;
        float cb = (uvB.x >= 0.0 && uvB.x <= 1.0 && uvB.y >= 0.0 && uvB.y <= 1.0) ? Texture2DSampleLevel(MainTex, MainTexSampler, pB, 0.0).b : 0.0;

        float3 glassCol = float3(cr, cg, cb) * 1.28 + float3(0.04, 0.08, 0.14);
        // Glossy 4K specular dome highlight + fresnel crystal rim!
        float3 norm = float3(nd.x, nd.y, nz);
        float3 lightDir = normalize(float3(-0.45, -0.52, 0.72));
        float spec = pow(saturate(dot(norm, lightDir)), 36.0);
        float fres = pow(1.0 - nz, 3.0);
        glassCol += float3(1.15, 1.25, 1.45) * spec * 1.1 + float3(0.38, 0.72, 1.25) * fres * 0.85;
        col = lerp(col, glassCol, smoothstep(rad, rad - 0.004, dist));
    }
}
else if (m < 8.5)
{
    // MODE 8: ROTOZOOMER - Smooth 4K Infinite Spinning/Zooming Tiled Plane sampling Native 1993 320x200 Demon Face!
    float ang = ParamA.x;
    float zoom = ParamA.y;
    float2 p = (UV - 0.5) * float2(aspect, 1.0);
    float r = length(p);
    float ca = cos(ang), sa = sin(ang);
    float2 rp = float2(p.x * ca - p.y * sa, p.x * sa + p.y * ca) * zoom;
    // Preserve authentic 4:3 CRT aspect ratio for each 320x200 LENSPIC.LBM tile!
    float2 tuv = float2(rp.x * 0.75, rp.y) + 0.5 + float2(Time * 0.12, Time * 0.08);
    float2 wuv = frac(tuv);
    float2 pixUV = (floor(min(wuv, 0.99999) * float2(320.0, 200.0)) + 0.5) / float2(320.0, 200.0);
    col = Texture2DSampleLevel(MainTex, MainTexSampler, pixUV, 0.0).rgb;
    col *= (1.06 + Bass * 0.22);
    col *= (1.0 - 0.18 * r * r);
}
else if (m < 9.5)
{
    // MODE 9: PLASMA - 4K HDR Multi-Octave Interference Waves!
    float2 p = (UV - 0.5) * float2(aspect, 1.0) * 3.1;
    float v = sin(p.x * 1.8 + Time * 1.45);
    v += sin(p.y * 2.1 - Time * 1.25);
    v += sin((p.x + p.y) * 1.55 + Time * 0.95);
    float2 c1 = p + float2(sin(Time * 0.65) * 1.6, cos(Time * 0.82) * 1.4);
    float2 c2 = p + float2(cos(Time * 0.52) * 1.8, sin(Time * 0.91) * 1.5);
    v += sin(length(c1) * 3.2 - Time * 2.6);
    v += cos(length(c2) * 2.7 + Time * 2.1);
    v = v * 0.2 + 0.5;

    float ph = ParamA.x * 6.28318 + v * 6.0 + Bass * 0.35;
    float3 pal1 = 0.5 + 0.5 * cos(ph + float3(0.0, 1.85, 3.65));
    float3 pal2 = 0.5 + 0.5 * sin(ph * 1.15 + float3(0.4, 2.2, 4.4));
    float blend = 0.5 + 0.5 * sin(Time * 0.45);
    col = pow(saturate(lerp(pal1, pal2, blend)), 1.25) * (1.12 + Bass * 0.35);
}
else if (m < 10.5)
{
    // MODE 10: WATER - Raytraced Mirror Spheres & Water with MIEKKA.SCI Sword Mapped Directly
    // onto the Water Ripples, Chrome Face, Cheek, and Shoulder (WAT1..3.DAT 16-bit UV map)!
    // Zero screen-wide ripple distortion and zero floating sword in front!
    float3 bg = Texture2DSample(MainTex, MainTexSampler, UV).rgb;
    float3 uvMask = Texture2DSample(AuxTex, AuxTexSampler, UV).rgb;
    float surfMask = smoothstep(0.15, 0.65, uvMask.b);
    float scrollOff = ParamA.x;
    float swordU = uvMask.r * (158.0 / 720.0) + scrollOff;
    float swordV = saturate(uvMask.g);
    // Exact nearest-neighbor pixel-center snap on native 720x42 1993 MIEKKA.SCI sword strip
    // for crisp retro pixel-art contrast against the glossy 4K water & chrome surfaces!
    float2 pixUV = (floor(float2(frac(swordU) * 720.0, min(swordV, 0.9999) * 42.0)) + 0.5) / float2(720.0, 42.0);
    float4 sw = Texture2DSampleLevel(AuxTex2, AuxTex2Sampler, pixUV, 0.0);
    float blend = saturate(sw.a * surfMask);
    col = lerp(bg, sw.rgb * (1.08 + Bass * 0.15), blend);
}
else if (m < 11.5)
{
    // MODE 11: JPLOGO - Native 1993 185x400 Ice Kingdom Valkyrie + Smooth 4K Rubber Jelly Drop & Wobble!
    float dropY = ParamA.x;
    float wobbleAmp = ParamA.y;
    float wobblePhase = ParamA.z;
    // Exact 1993 Mode-X CRT display aspect for 185x400 (pixels are 5/3 wider than tall -> 185*5 / (3*400))
    float imgAspect = (185.0 * 5.0) / (3.0 * 400.0);
    float scaleX = aspect / imgAspect;

    // Smooth 4K per-scanline elastic jelly wave + vertical squash/stretch!
    float yNorm = UV.y + dropY;
    float jellyX = sin(yNorm * 9.5 + wobblePhase) * wobbleAmp * (1.0 - saturate(yNorm) * 0.35);
    float squashY = 1.0 + cos(wobblePhase) * wobbleAmp * 0.85;
    float2 tuv = float2((UV.x - 0.5 + jellyX) * scaleX + 0.5, (yNorm - 0.5) / squashY + 0.5);

    if (tuv.x >= 0.0 && tuv.x <= 1.0 && tuv.y >= 0.0 && tuv.y <= 1.0)
    {
        float2 pixUV = (floor(min(tuv, 0.99999) * float2(185.0, 400.0)) + 0.5) / float2(185.0, 400.0);
        col = Texture2DSampleLevel(MainTex, MainTexSampler, pixUV, 0.0).rgb * 1.08;
        // Razor-crisp 4K anti-aliased outer silhouette keeping Marvel's symmetrical 2px white frame bright!
        float edge = smoothstep(0.0, 0.004, tuv.x) * smoothstep(1.0, 0.996, tuv.x)
                   * smoothstep(0.0, 0.003, tuv.y) * smoothstep(1.0, 0.997, tuv.y);
        col *= edge;
    }
}
else if (m < 12.5)
{
    // MODE 12: EndLogo - Native 1993 320x400 Iconic FUTURE CREW Hex Nuts + 4K Stars & Metallic Glint!
    float imgAspect = 4.0 / 3.0;
    float scaleX = aspect / imgAspect;
    float2 tuv = float2((UV.x - 0.5) * scaleX + 0.5, UV.y);
    // 4K twinkling stars behind the nuts
    float2 st = float2(UV.x * aspect, UV.y) * 90.0;
    float2 id = floor(st);
    float h = frac(sin(dot(id, float2(127.1, 311.7))) * 43758.5453);
    if (h > 0.975)
    {
        col = float3(0.75, 0.88, 1.0) * smoothstep(0.15, 0.01, length(frac(st) - 0.5)) * 0.85;
    }
    if (tuv.x >= 0.0 && tuv.x <= 1.0 && tuv.y >= 0.0 && tuv.y <= 1.0)
    {
        float2 pixUV = (floor(min(tuv, 0.99999) * float2(320.0, 400.0)) + 0.5) / float2(320.0, 400.0);
        float3 nut = Texture2DSampleLevel(MainTex, MainTexSampler, pixUV, 0.0).rgb;
        float mask = smoothstep(0.02, 0.09, max(nut.r, max(nut.g, nut.b)));
        float glint = exp(-pow((UV.x - UV.y * 0.5 - frac(Time * 0.14) * 2.2 + 0.6) * 14.0, 2.0));
        col = lerp(col, nut * 1.15 + float3(0.45, 0.72, 1.1) * glint * 0.45, mask);
    }
}
else if (m < 13.5)
{
    // MODE 13: Backdrop Texture (U2A Twilight Canyon / Comanche Sky)
    col = Texture2DSample(MainTex, MainTexSampler, UV).rgb * 1.08;
    float starAmt = ParamA.z;
    if (starAmt > 0.05 && UV.y < 0.6)
    {
        float2 st = float2(UV.x * aspect, UV.y) * 105.0;
        float2 id = floor(st);
        float h = frac(sin(dot(id, float2(127.1, 311.7))) * 43758.5453);
        if (h > 0.975)
        {
            col += smoothstep(0.14, 0.01, length(frac(st) - 0.5)) * float3(0.85, 0.92, 1.0) * starAmt * (1.0 - UV.y / 0.6);
        }
    }
}
else
{
    // MODE 14: Glenz 3D Reflective Brushed-Purple Checkerboard Floor (crisp 4K procedural!)
    float2 tiles = floor(UV * float2(10.0, 8.0));
    float chk = fmod(tiles.x + tiles.y, 2.0);
    float brushed = 0.88 + 0.12 * sin((UV.x * 160.0 + UV.y * 160.0) + sin(UV.y * 40.0));
    float3 darkTile  = float3(0.055, 0.032, 0.115) * brushed;
    float3 lightTile = float3(0.185, 0.115, 0.315) * brushed;
    col = lerp(darkTile, lightTile, chk) * (1.02 + Bass * 0.22);
    // Crisp metallic bevel border around floor slab (keep bottom front edge full-bright flush to screen!)
    float2 bdist = min(UV, 1.0 - UV);
    float rimLine = 1.0 - smoothstep(0.010, 0.024, min(bdist.x, UV.y));
    col = lerp(col, float3(0.36, 0.26, 0.58), rimLine * 0.72);
    float edgeFade = smoothstep(0.0, 0.012, bdist.x) * smoothstep(0.0, 0.012, UV.y);
    col *= edgeFade;
}

col *= Fade;
col = lerp(col, float3(1.8, 1.9, 2.1), saturate(Flash));
return col;
"""

fx_custom = MEL.create_material_expression(m_fx, unreal.MaterialExpressionCustom, -350, 120)
fx_custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
fx_custom.set_editor_property("code", SCREEN_FX_HLSL)

fx_in_names = ("UV", "MainTex", "AuxTex", "AuxTex2", "Mode", "Time", "GlobalTime", "Bass", "Mid", "Fade", "Flash", "ParamA", "ParamB")
fx_inputs = []
for nm in fx_in_names:
    inp = unreal.CustomInput()
    inp.set_editor_property("input_name", nm)
    fx_inputs.append(inp)
fx_custom.set_editor_property("inputs", fx_inputs)

MEL.connect_material_expressions(fx_uv, "", fx_custom, "UV")
MEL.connect_material_expressions(fx_mtex, "", fx_custom, "MainTex")
MEL.connect_material_expressions(fx_atex, "", fx_custom, "AuxTex")
MEL.connect_material_expressions(fx_atex2, "", fx_custom, "AuxTex2")
MEL.connect_material_expressions(fx_mode, "", fx_custom, "Mode")
MEL.connect_material_expressions(fx_time, "", fx_custom, "Time")
MEL.connect_material_expressions(fx_gtime, "", fx_custom, "GlobalTime")
MEL.connect_material_expressions(fx_bass, "", fx_custom, "Bass")
MEL.connect_material_expressions(fx_mid, "", fx_custom, "Mid")
MEL.connect_material_expressions(fx_fade, "", fx_custom, "Fade")
MEL.connect_material_expressions(fx_flash, "", fx_custom, "Flash")
MEL.connect_material_expressions(fx_pa, "", fx_custom, "ParamA")
MEL.connect_material_expressions(fx_pb, "", fx_custom, "ParamB")

MEL.connect_material_property(fx_custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

MEL.recompile_material(m_fx)
EAL.save_asset("/Game/Materials/M_SR_ScreenFX")


# ---------------------------------------------------------------------------
# 6. Create clean empty startup map /Game/Maps/SecondReality
# ---------------------------------------------------------------------------
print("Creating /Game/Maps/SecondReality...")
level_subsys = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
level_subsys.new_level("/Game/Maps/SecondReality")
level_subsys.save_current_level()

print("ALL UE 5.8 MATERIALS AND MAP GENERATED SUCCESSFULLY!")
