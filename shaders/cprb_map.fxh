// CPR&B dynamic map backend. Center data lives in a float texture uploaded by the optional
// d3dx9_42 bridge. The effect's per-center parameters are CPU-side only, with no GPU register per center.
// A preorder BVH and escape links give exact nearest-two results without a fixed center/faction palette.
// --- look, tune freely, then rebuild the shaders (tools/build_shaders.py) ----------------------
#define CPRB_FADE_NEAR   45.0f   // camera distance below which there is no fill (pure physical map)
#define CPRB_FADE_FAR    110.0f  // camera distance with full fill
#define CPRB_BORDER_PX   1.6f    // country border half-width in screen pixels
#define CPRB_BORDER_MIN  0.05f   // ...but never thinner than this many map units
#define CPRB_BORDER_ALPHA 0.85f
#define CPRB_BORDER_COLOR float3(0.07f, 0.06f, 0.05f)
#define CPRB_GLOW_PX     12.0f   // width of the country-coloured glow inside each border, screen pixels
#define CPRB_GLOW_MIN    0.7f    // ...but never narrower than this many map units (zoomed in)
#define CPRB_GLOW_ALPHA  0.55f   // at the default opacity; scales with the opacity setting
#define CPRB_PROVINCE_ALPHA 0.30f // faint lines between provinces of the same owner (zoomed out)
#define CPRB_DEFAULT_OPACITY 0.6f // opacity the glow and province line strengths are tuned for
#define CPRB_WARP        0.9f    // how wavy the borders are, in map units (0 = straight lines)


float cprbprotocol = 2.0f;
float cprbcount = 0.0f;       // filled by the patcher, not compiled into pixel constants
float cprbepoch = 0.0f;       // script commits one complete frame
float4 cprbsize = 0.0f;       // bridge sets (texture width, height, node count, ready)
float cprbunit = 0.0f;
float cprbopacity = 0.0f;

float4 cprb_texel(float address)
{
    float row = floor(address / cprbsize.x);
    float2 uv = (float2(address - row * cprbsize.x, row) + 0.5f) / cprbsize.xy;
    return tex2Dlod(GrassTextureSampler, float4(uv, 0.0f, 0.0f));
}

void cprb_search(float2 p, out float4 near1, out float4 near2)
{
    near1 = float4(1e30f, 0, 0, 0);
    near2 = near1;
    float cursor = 0.0f;
    // SM3 loop counters have bounded ranges. Three nested loops cover every exactly
    // addressable node; early exits make the ordinary path only a few dozen visits.
    [loop] for (int page = 0; page < 255; ++page)
    {
        [loop] for (int block = 0; block < 255; ++block)
        {
            [loop] for (int item = 0; item < 255; ++item)
            {
                if (cursor >= cprbsize.z) break;
                float4 box = cprb_texel(cursor * 3.0f);
                float4 meta = cprb_texel(cursor * 3.0f + 1.0f);
                float2 delta = max(max(box.xy - p, p - box.zw), 0.0f);
                float distance = dot(delta, delta);
                if (distance > near2.x) cursor = meta.x;
                else
                {
                    if (meta.y > 0.5f)
                    {
                        float4 candidate = float4(distance, cursor, box.xy);
                        if (distance < near1.x) { near2 = near1; near1 = candidate; }
                        else if (distance < near2.x) near2 = candidate;
                    }
                    cursor += 1.0f;
                }
            }
            if (cursor >= cprbsize.z) break;
        }
        if (cursor >= cprbsize.z) break;
    }
}

// cprb_in = (world x, world y, camera distance, 1); col is the final terrain colour.
float3 cprb_apply(float3 col, float4 cprb_in)
{
	// size of one screen pixel in map units (taken before any dynamic branch)
	float pixel = max(fwidth(cprb_in.x), fwidth(cprb_in.y));
	if (cprbunit <= 0.0f || cprbsize.w < 0.5f)
		return col;

	float2 p = cprb_in.xy;
	p += CPRB_WARP * float2(sin(p.y * 0.37f + 1.7f * sin(p.x * 0.23f)) + 0.4f * sin(p.y * 1.3f + p.x * 0.7f),
	                        sin(p.x * 0.41f + 1.3f * sin(p.y * 0.29f)) + 0.4f * sin(p.x * 1.1f - p.y * 0.9f));

    float4 near1, near2;
    cprb_search(p, near1, near2);
    float2 owner1 = cprb_texel(near1.y * 3.0f + 1.0f).zw;
    float2 owner2 = cprb_texel(near2.y * 3.0f + 1.0f).zw;
    float edge = (cprbsize.z > 1.0f)
        ? (near2.x - near1.x) / (2.0f * length(near1.zw - near2.zw) + 1e-9f) : 1e20f;

	// 0 when zoomed in (physical map), 1 when zoomed out (political map)
	float zoom = smoothstep(CPRB_FADE_NEAR, CPRB_FADE_FAR, cprb_in.z);
	float3 fac = cprb_texel(near1.y * 3.0f + 2.0f).rgb;
    if (dot(fac, 1.0f) < 0.01f) fac = float3(0.55f, 0.55f, 0.55f);
	// fill strength chosen in game (0..1); the glow and province lines follow it, the border line does not
	float opacity = saturate(cprbopacity / (100.0f * cprbunit));
	float accents = saturate(opacity / CPRB_DEFAULT_OPACITY);

	// fill: country colour shaded by the terrain brightness, so relief stays readable
	col = saturate(col);
	float lum = dot(col, float3(0.30f, 0.59f, 0.11f));
	float3 political = fac * (0.55f + 0.65f * lum);
	col = lerp(col, political, opacity * zoom);

	float aa = pixel + 1e-4f;
	if (any(abs(owner1 - owner2) > 0.5f))
	{
		// country border: a glow of this side's colour fading inwards, then a fixed dark line on top
		float glow_width = max(CPRB_GLOW_PX * pixel, CPRB_GLOW_MIN);
		float glow = 1.0f - saturate(edge / glow_width);
		col = lerp(col, fac, glow * glow * CPRB_GLOW_ALPHA * accents);

		float width = max(CPRB_BORDER_PX * pixel, CPRB_BORDER_MIN);
		float stroke = 1.0f - smoothstep(width, width + aa, edge);
		col = lerp(col, CPRB_BORDER_COLOR, stroke * CPRB_BORDER_ALPHA);
	}
	else
	{
		float width = max(CPRB_BORDER_PX * pixel, CPRB_BORDER_MIN) * 0.4f;
		float stroke = 1.0f - smoothstep(width, width + aa, edge);
		col = lerp(col, fac * 0.45f, stroke * CPRB_PROVINCE_ALPHA * zoom * accents);
	}
	return col;
}

// The map terrain techniques need shader model 3 for the search above.
#define DEFINE_TECHNIQUES_CPRB(tech_name, vs_name, ps_name)	\
				technique tech_name	\
				{ pass P0 { VertexShader = compile vs_3_0 vs_name(PCF_NONE); \
							PixelShader = compile ps_3_0 ps_name(PCF_NONE);} } \
				technique tech_name##_SHDW	\
				{ pass P0 { VertexShader = compile vs_3_0 vs_name(PCF_DEFAULT); \
							PixelShader = compile ps_3_0 ps_name(PCF_DEFAULT);} } \
				technique tech_name##_SHDWNVIDIA	\
				{ pass P0 { VertexShader = compile vs_3_0 vs_name(PCF_NVIDIA); \
							PixelShader = compile ps_3_0 ps_name(PCF_NVIDIA);} }
