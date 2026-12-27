// PhaseScope — Split-Screen Optical Pan Stage HLSL Shader (SM 5.0)
// Renders three precision optical test scenes side-by-side:
//   Left  (u < curtain): RAW integer-frame packet bucketing (shows real aliasing judder + amber tint)
//   Right (u > curtain): SUB-FRAME QPC resampled camera pan (smooth velocity + teal tint)
// Colors output in linear scRGB (or sRGB when SDR flag set) with OLED-safe luminance scaling.

cbuffer PanCB : register(b0) {
    float2 uResolution;      // Stage rect size in physical px
    float  uRawOffset;       // Camera pan phase (raw bucketed) in normalized units
    float  uSmoothOffset;    // Camera pan phase (sub-frame resampled) in normalized units

    float  uPrevRawOffset;   // Previous frame raw offset (for crisp velocity ghost cue)
    float  uPrevSmoothOffset;// Previous frame smooth offset
    float  uCurtainX;        // 0..1 split curtain position
    float  uViewMode;        // 0 = Split A/B, 1 = Full Raw, 2 = Full Resampled

    float  uScene;           // 0 = Vernier Horizon, 1 = Deep Space, 2 = FPS Sightline
    float  uSdrScale;        // Linear scRGB scale (e.g. 1.0..2.0 for HDR; 1.0 for SDR)
    float  uIsHdr;           // 1.0 = scRGB linear FP16, 0.0 = sRGB UNORM
    float  uTimeSec;         // Subtle ambient reference line time

    float  uRawRipple;       // 0..1 normalized raw jitter severity for micro-ghost indicator
    float  uIsLightTheme;    // 0 = OLED Dark, 1 = Studio Light (stage stays dark-contrast optical well)
    float  uDpiScale;        // 1.0, 1.5, 2.0 etc.
    float  uPad;
};

struct VSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSOut VSMain(uint vid : SV_VertexID) {
    VSOut o;
    float2 verts[3] = {
        float2(-1.0, -1.0),
        float2(-1.0,  3.0),
        float2( 3.0, -1.0)
    };
    o.pos = float4(verts[vid], 0.0, 1.0);
    o.uv  = float2(verts[vid].x * 0.5 + 0.5, 0.5 - verts[vid].y * 0.5);
    return o;
}

float Hash21(float2 p) {
    p = frac(p * float2(234.34, 435.345));
    p += dot(p, p + 34.23);
    return frac(p.x * p.y);
}

float3 LinearToSrgb(float3 c) {
    c = max(c, 0.0);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(c, 1.0 / 2.4) - 0.055;
    return lerp(lo, hi, step(0.0031308, c));
}

float3 OutputColor(float3 linearCol) {
    linearCol = max(linearCol, 0.0);
    if (uIsHdr > 0.5) {
        return linearCol * uSdrScale;
    }
    return LinearToSrgb(linearCol);
}

// Scene 0: Vernier Horizon — architectural vertical columns + horizon cross-ticks
// Makes even 2-3% velocity ripple jump right out on high-refresh OLEDs.
float3 SceneVernier(float2 px, float2 res, float camOffset, float prevOffset, float3 accent, float3 accentDim, float isRaw) {
    float3 col = float3(0.004, 0.006, 0.009); // Deep optical near-black OLED well

    // Subtle horizontal reticle guides
    float cy = res.y * 0.5;
    float dyC = abs(px.y - cy);
    float dyQ1 = abs(px.y - res.y * 0.25);
    float dyQ2 = abs(px.y - res.y * 0.75);
    float lineW = max(1.0, uDpiScale * 0.75);
    col += float3(0.022, 0.030, 0.042) * smoothstep(lineW + 0.6, 0.0, dyC);
    col += float3(0.009, 0.013, 0.019) * smoothstep(lineW + 0.6, 0.0, min(dyQ1, dyQ2));

    // Subtle top/bottom bezel vignette inside stage
    float vigTop = smoothstep(0.0, 28.0 * uDpiScale, px.y);
    float vigBot = smoothstep(0.0, 28.0 * uDpiScale, res.y - px.y);

    // Repeating vernier pitch calibrated to physical DPI
    float pitch = 92.0 * uDpiScale;
    float worldX = px.x + camOffset * pitch;
    float prevWorldX = px.x + prevOffset * pitch;

    // Fine background millimeter ticks (1/4 pitch) along top & bottom vernier rails
    float subTick = abs(frac(worldX / (pitch * 0.25) + 0.5) - 0.5) * (pitch * 0.25);
    float tickBand = step(abs(px.y - cy), res.y * 0.37) * step(res.y * 0.32, abs(px.y - cy));
    float topRail = smoothstep(10.0 * uDpiScale, 0.0, px.y) * smoothstep(1.0 * uDpiScale, 0.0, subTick);
    col += accentDim * (0.28 * tickBand * smoothstep(1.1 * uDpiScale, 0.0, subTick));
    col += float3(0.18, 0.23, 0.30) * topRail * 0.45;

    // Main vertical vernier bar
    float cell = frac(worldX / pitch);
    float distBar = abs(cell - 0.5) * pitch;
    float barHalf = 3.8 * uDpiScale;
    float barVert = smoothstep(res.y * 0.11, res.y * 0.13, px.y) * smoothstep(res.y * 0.11, res.y * 0.13, res.y - px.y);
    float bar = smoothstep(barHalf + 1.0, barHalf - 0.3, distBar) * barVert;

    // Trailing frame-step ghost (only on RAW side when jitter exists — shows integer-bucket jump!)
    float prevCell = frac(prevWorldX / pitch);
    float distPrev = abs(prevCell - 0.5) * pitch;
    float barPrev = smoothstep(barHalf + 0.6, barHalf - 0.5, distPrev) * barVert;
    float deltaPx = abs(camOffset - prevOffset) * pitch;
    if (isRaw > 0.5 && deltaPx > 0.5 && uRawRipple > 0.01) {
        float ghostStrength = clamp(uRawRipple * 0.42, 0.0, 0.28);
        col = lerp(col, accentDim * 0.85, barPrev * ghostStrength * (1.0 - bar));
    }

    // Main razor-crisp bar fill with subtle optical sheen
    col = lerp(col, accent * 0.72, bar);

    // Precision white cross-tick at horizon centerline
    float tickH = smoothstep(1.0 * uDpiScale + 0.4, 0.0, dyC) * smoothstep(barHalf * 3.1, barHalf * 2.4, distBar);
    col += float3(0.75, 0.82, 0.88) * tickH;

    // Subtle secondary micro-slot inside bar
    float slot = smoothstep(0.9 * uDpiScale, 0.0, distBar) * barVert * 0.22;
    col += float3(0.65, 0.72, 0.78) * slot * (1.0 - smoothstep(0.0, 6.0 * uDpiScale, dyC));

    return col * lerp(0.55, 1.0, min(vigTop, vigBot));
}

// Scene 1: Deep Space — true OLED #000000 pitch black with calibrated parallax star planes
float3 SceneDeepSpace(float2 px, float2 res, float camOffset, float prevOffset, float3 accent, float3 accentDim, float isRaw) {
    float3 col = float3(0.0, 0.0, 0.0); // True 0-nit OLED black
    float scale = 72.0 * uDpiScale;

    [unroll]
    for (int layer = 0; layer < 3; ++layer) {
        float depth = (layer == 0) ? 0.35 : ((layer == 1) ? 0.75 : 1.35);
        float cellSz = scale * (layer == 0 ? 0.85 : (layer == 1 ? 1.15 : 1.65));
        float2 p = float2(px.x + camOffset * 92.0 * uDpiScale * depth, px.y) / cellSz;
        float2 id = floor(p);
        float2 f = frac(p) - 0.5;
        float h = Hash21(id + float(layer) * 19.7);
        if (h > 0.52) {
            float2 jitter = float2(Hash21(id + 3.1) - 0.5, Hash21(id + 7.7) - 0.5) * 0.58;
            float d = length(f - jitter) * cellSz;
            float r = (layer == 0 ? 1.1 : (layer == 1 ? 1.7 : 2.5)) * uDpiScale;
            float star = smoothstep(r + 0.9, max(0.2, r * 0.35), d);
            float3 scol = lerp(float3(0.65, 0.74, 0.85), accent, 0.48 + 0.25 * layer);
            col += scol * star * (0.28 + 0.42 * h);
        }

        // Subtle echo on raw jitter layer
        if (isRaw > 0.5 && layer == 2 && uRawRipple > 0.01) {
            float2 p2 = float2(px.x + prevOffset * 92.0 * uDpiScale * depth, px.y) / cellSz;
            float2 id2 = floor(p2);
            float2 f2 = frac(p2) - 0.5;
            float h2 = Hash21(id2 + float(layer) * 19.7);
            if (h2 > 0.52) {
                float2 j2 = float2(Hash21(id2 + 3.1) - 0.5, Hash21(id2 + 7.7) - 0.5) * 0.58;
                float d2 = length(f2 - j2) * cellSz;
                float r2 = 2.2 * uDpiScale;
                col += accentDim * smoothstep(r2 + 0.8, 0.3, d2) * clamp(uRawRipple * 0.35, 0.0, 0.22);
            }
        }
    }

    // Center faint horizon guide tick
    float cy = res.y * 0.5;
    float reticle = smoothstep(1.0 * uDpiScale, 0.0, abs(px.y - cy));
    col += float3(0.014, 0.020, 0.028) * reticle;
    return col;
}

// Scene 2: FPS Sightline — perspective architectural corridor wireframe mimicking real yaw camera pan
float3 SceneSightline(float2 px, float2 res, float camOffset, float prevOffset, float3 accent, float3 accentDim, float isRaw) {
    float3 col = float3(0.004, 0.006, 0.009);
    float2 norm = (px - res * 0.5) / max(res.y, 1.0);
    float yawShift = camOffset * 0.16;
    float angle = atan2(norm.x, 0.85) + yawShift;

    // Perspective vertical pillars spaced uniformly in yaw angle
    float pillarPeriod = 0.22;
    float pCell = frac(angle / pillarPeriod);
    float distAngle = abs(pCell - 0.5) * pillarPeriod;
    float pHalf = 0.0085;
    float vMask = smoothstep(0.49, 0.44, abs(norm.y));
    float pillar = smoothstep(pHalf + 0.003, pHalf - 0.001, distAngle) * vMask;

    // Subtle distance rings on floor & ceiling with analytic fwidth() anti-aliasing
    float absY = max(abs(norm.y), 0.02);
    float z = 0.36 / absY;
    float gzCoord = z * 0.45;
    float gaCoord = angle / (pillarPeriod * 0.5);
    float gzDist = abs(frac(gzCoord + 0.5) - 0.5) / max(fwidth(gzCoord), 1e-4);
    float gaDist = abs(frac(gaCoord + 0.5) - 0.5) / max(fwidth(gaCoord), 1e-4);
    float floorMask = smoothstep(0.11, 0.145, abs(norm.y));
    float distFade = 1.0 / (1.0 + z * 0.09);
    float gLineZ = smoothstep(1.35, 0.25, gzDist) * distFade;
    float gLineA = smoothstep(1.25, 0.20, gaDist) * (0.45 + 0.45 * distFade);
    float gLine = max(gLineZ, gLineA) * floorMask;

    col += accentDim * gLine * 0.85;

    // Crisp 1px horizon line
    float horizon = smoothstep(1.15 * uDpiScale, 0.0, abs(px.y - res.y * 0.5));
    col += float3(0.08, 0.11, 0.15) * horizon;

    // Architectural door/pillar vertical bars with derivative-crisp edges
    float pDistPx = abs(distAngle - pHalf) / max(fwidth(angle), 1e-5);
    float hollow = smoothstep(0.0028, 0.0046, distAngle);
    float pillarEdge = smoothstep(1.2, 0.0, pDistPx) * vMask * 0.25;
    col = lerp(col, accent * (0.35 + 0.42 * hollow), pillar * smoothstep(0.0, 0.08, abs(norm.y) + 0.04));
    col += accent * pillarEdge;

    // Tiny ghost bar for RAW side
    if (isRaw > 0.5 && uRawRipple > 0.01) {
        float prevAngle = atan2(norm.x, 0.85) + prevOffset * 0.16;
        float prevDist = abs(frac(prevAngle / pillarPeriod) - 0.5) * pillarPeriod;
        float prevPillar = smoothstep(pHalf + 0.002, pHalf - 0.001, prevDist) * vMask;
        col = lerp(col, accentDim * 0.9, prevPillar * (1.0 - pillar) * clamp(uRawRipple * 0.32, 0.0, 0.22));
    }

    // Center angular compass ticks along horizon
    float tick = smoothstep(0.018, 0.0, abs(norm.y)) * smoothstep(0.008, 0.0, abs(frac(angle / 0.055) - 0.5));
    col += float3(0.55, 0.62, 0.72) * tick * 0.55;
    return col;
}

float4 PSMain(VSOut i) : SV_TARGET {
    float2 px = i.uv * uResolution;
    bool isLeft = (uViewMode < 0.5) ? (i.uv.x < uCurtainX) : (uViewMode < 1.5);
    float isRaw = isLeft ? 1.0 : 0.0;

    float3 amber = float3(0.79, 0.39, 0.042);     // Linear sRGB approx of #E5A93B
    float3 amberDim = float3(0.18, 0.085, 0.014);
    float3 teal = float3(0.032, 0.56, 0.42);      // Linear sRGB approx of #32C5AD
    float3 tealDim = float3(0.009, 0.095, 0.075);

    float3 accent = isLeft ? amber : teal;
    float3 accentDim = isLeft ? amberDim : tealDim;
    float cam = isLeft ? uRawOffset : uSmoothOffset;
    float prev = isLeft ? uPrevRawOffset : uPrevSmoothOffset;

    float3 col;
    if (uScene < 0.5) {
        col = SceneVernier(px, uResolution, cam, prev, accent, accentDim, isRaw);
    } else if (uScene < 1.5) {
        col = SceneDeepSpace(px, uResolution, cam, prev, accent, accentDim, isRaw);
    } else {
        col = SceneSightline(px, uResolution, cam, prev, accent, accentDim, isRaw);
    }

    // Crisp hairline optical curtain divider when in Split A/B mode
    if (uViewMode < 0.5) {
        float curtainPx = abs(px.x - uCurtainX * uResolution.x);
        float cLine = smoothstep(1.1 * uDpiScale, 0.25, curtainPx);
        col = lerp(col, float3(0.82, 0.86, 0.91), cLine * 0.9);
    }

    return float4(OutputColor(col), 1.0);
}
