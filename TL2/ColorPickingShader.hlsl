// 정점 포맷: POSITION/NORMAL/COLOR/TEXCOORD (레이아웃만 맞추면 됨)
cbuffer ModelCB : register(b0)
{
    float4x4 Model;
};

cbuffer ViewProjCB : register(b1)
{
    float4x4 View;
    float4x4 Proj;
};

// 액터 UUID
cbuffer PerObjectCB : register(b2)
{
    uint ObjectUUID;
    uint padA;
    uint padB;
    uint padC;
};

struct VSIn
{
    float3 Pos : POSITION;
    float4 Nrm : NORMAL;
    float4 Col : COLOR;
    float2 UV : TEXCOORD;
};

struct VSOut
{
    float4 PosH : SV_POSITION;
};

VSOut mainVS(VSIn i)
{
    VSOut o;
    float4 wpos = mul(float4(i.Pos, 1.0), Model);
    float4 vpos = mul(wpos, View);
    o.PosH = mul(vpos, Proj);
    return o;
}

// 컬러ID 텍스처 포맷: R32_UINT → PS는 정수 반환
uint mainPS(VSOut i) : SV_Target
{
    return ObjectUUID;
}
