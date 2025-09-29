// ColorPickDebug.hlsl

// =======================
// 정점 셰이더
// =======================
struct VS_OUT
{
    float4 PosH : SV_POSITION;
    float2 UV : TEXCOORD0;
};

VS_OUT mainVS(uint id : SV_VertexID)
{
    VS_OUT o;

    // 전체 화면 삼각형 (Fullscreen Triangle)
    float2 verts[3] =
    {
        float2(-1.0f, -1.0f),
        float2(-1.0f, 3.0f),
        float2(3.0f, -1.0f)
    };

    o.PosH = float4(verts[id], 0.0f, 1.0f);
    o.UV = (verts[id] * 0.5f) + 0.5f;

    return o;
}

// =======================
// 픽셀 셰이더
// =======================

// UUID가 들어있는 정수 텍스처
Texture2D<uint> ColorIDTex : register(t0);
SamplerState PointSampler : register(s0);

// 뷰포트 사이즈 (ColorPicking.cpp에서 DebugViewportCB로 세팅)
cbuffer ViewportCB : register(b0)
{
    uint Width;
    uint Height;
    uint pad0;
    uint pad1;
};

// uint → 가시화용 색 변환
float3 IDToColor(uint id)
{
    // UUID를 R,G,B 채널에 분해 (0~255 스케일)
    uint r = (id >> 0) & 0xFF;
    uint g = (id >> 8) & 0xFF;
    uint b = (id >> 16) & 0xFF;

    return float3(r, g, b) / 255.0f;
}

float4 mainPS(VS_OUT input) : SV_Target
{
    // 화면 좌표 → 텍스처 좌표 변환
    uint2 coord = uint2(input.UV.x * Width, input.UV.y * Height);

    // UUID 읽기
    uint id = ColorIDTex.Load(uint3(coord, 0));

    if (id == 0)
    {
        // 아무 오브젝트 없는 곳은 검정
        return float4(0, 0, 0, 1);
    }

    // UUID → 디버그 색상
    return float4(IDToColor(id), 1.0f);
}
