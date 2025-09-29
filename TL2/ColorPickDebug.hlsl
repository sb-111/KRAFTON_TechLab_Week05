// =======================
// 정점 셰이더
// =======================
struct VS_OUT
{
    float4 PosH : SV_POSITION;
    float2 UV : TEXCOORD0;
};

// 풀스크린 삼각형: SV_VertexID 기반
VS_OUT mainVS(uint vid : SV_VertexID)
{
    VS_OUT o;

    // 3개의 꼭짓점으로 전체 화면을 덮는 삼각형 생성
    float2 pos = float2((vid << 1) & 2, vid & 2);
    o.PosH = float4(pos * float2(2, -2) + float2(-1, 1), 0, 1);

    // UV 0~1 범위
    o.UV = pos;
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

// UUID → 가시화 색 변환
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
    // UV → 텍스처 좌표 변환
    uint2 coord = uint2(input.UV.x * Width, input.UV.y * Height);

    // UUID 읽기 (R32_UINT은 반드시 Load 사용)
    uint id = ColorIDTex.Load(uint3(coord, 0));

    if (id == 0)
    {
        // 아무 오브젝트 없는 곳은 검정
        return float4(0, 0, 0, 1);
    }

    // UUID → RGB 디버그 색상
    return float4(IDToColor(id), 1.0f);
}
