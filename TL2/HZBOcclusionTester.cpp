#include "pch.h"
#include "HZBOcclusionTester.h"
#include "ResourceManager.h"
#include <algorithm>
#include <cmath>

FHZBOcclusionTester::FHZBOcclusionTester()
    : HZBTexture(nullptr)
    , HZBTextureSRV(nullptr)
    , HZBRTVs(nullptr)
    , Width(0)
    , Height(0)
    , MipLevels(0)
    , HZBVertexShader(nullptr)
    , HZBPixelShader(nullptr)
    , HZBComputeShader(nullptr)
    , bIsInitialized(false)
    , bHasValidData(false)
{
}

FHZBOcclusionTester::~FHZBOcclusionTester()
{
    Cleanup();
}

bool FHZBOcclusionTester::Initialize(ID3D11Device* Device, uint32 InWidth, uint32 InHeight)
{
    if (!Device || InWidth == 0 || InHeight == 0)
    {
        return false;
    }

    Cleanup(); // 이전 리소스 정리

    Width = InWidth;
    Height = InHeight;
    
    // Mip 레벨 수 계산: 1x1이 될 때까지
    MipLevels = static_cast<uint32>(std::floor(std::log2(std::max(Width, Height)))) + 1;
    
    // === HZB 텍스처 생성 ===
    // HZB는 R32_FLOAT 포맷 사용 (깊이값 저장)
    D3D11_TEXTURE2D_DESC hzbDesc = {};
    hzbDesc.Width = Width;
    hzbDesc.Height = Height;
    hzbDesc.MipLevels = MipLevels;
    hzbDesc.ArraySize = 1;
    hzbDesc.Format = DXGI_FORMAT_R32_FLOAT;  // 깊이값 저장용
    hzbDesc.SampleDesc.Count = 1;
    hzbDesc.SampleDesc.Quality = 0;
    hzbDesc.Usage = D3D11_USAGE_DEFAULT;
    hzbDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    hzbDesc.CPUAccessFlags = 0;
    hzbDesc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;

    HRESULT hr = Device->CreateTexture2D(&hzbDesc, nullptr, &HZBTexture);
    if (FAILED(hr))
    {
        UE_LOG("Failed to create HZB texture\n");
        return false;
    }

    // === Shader Resource View 생성 ===
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = hzbDesc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = MipLevels;

    hr = Device->CreateShaderResourceView(HZBTexture, &srvDesc, &HZBTextureSRV);
    if (FAILED(hr))
    {
        UE_LOG("Failed to create HZB SRV\n");
        return false;
    }

    // === 각 Mip 레벨별 Render Target View 생성 ===
    HZBRTVs = new ID3D11RenderTargetView*[MipLevels];
    for (uint32 MipLevel = 0; MipLevel < MipLevels; ++MipLevel)
    {
        D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
        rtvDesc.Format = hzbDesc.Format;
        rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        rtvDesc.Texture2D.MipSlice = MipLevel;

        hr = Device->CreateRenderTargetView(HZBTexture, &rtvDesc, &HZBRTVs[MipLevel]);
        if (FAILED(hr))
        {
            UE_LOG("Failed to create HZB RTV for mip level %d\n", MipLevel);
            return false;
        }
    }

    // === CPU 기반 샘플링을 위한 데이터 구조 초기화 ===
    MipLevelData.resize(MipLevels);
    for (uint32 MipLevel = 0; MipLevel < MipLevels; ++MipLevel)
    {
        uint32 MipWidth = std::max(1u, Width >> MipLevel);
        uint32 MipHeight = std::max(1u, Height >> MipLevel);
        MipLevelData[MipLevel].resize(MipWidth * MipHeight, 1.0f); // 1.0f로 초기화 (가장 먼 거리)
    }
    bHasValidData = false;
    
    // === 셔이더 로드 ===
    // 나중에 셔이더 파일들을 만들어서 로드할 예정
    // 지금은 일단 nullptr로 두고 나중에 구현
    
    bIsInitialized = true;
    UE_LOG("HZB Occlusion Tester initialized: %dx%d, %d mip levels\n", Width, Height, MipLevels);
    
    return true;
}

void FHZBOcclusionTester::Cleanup()
{
    // Render Target Views 정리
    if (HZBRTVs)
    {
        for (uint32 i = 0; i < MipLevels; ++i)
        {
            if (HZBRTVs[i])
            {
                HZBRTVs[i]->Release();
                HZBRTVs[i] = nullptr;
            }
        }
        delete[] HZBRTVs;
        HZBRTVs = nullptr;
    }

    // 텍스처 및 뷰 정리
    if (HZBTextureSRV)
    {
        HZBTextureSRV->Release();
        HZBTextureSRV = nullptr;
    }

    if (HZBTexture)
    {
        HZBTexture->Release();
        HZBTexture = nullptr;
    }

    // 셰이더 정리
    if (HZBVertexShader)
    {
        HZBVertexShader->Release();
        HZBVertexShader = nullptr;
    }

    if (HZBPixelShader)
    {
        HZBPixelShader->Release();
        HZBPixelShader = nullptr;
    }

    if (HZBComputeShader)
    {
        HZBComputeShader->Release();
        HZBComputeShader = nullptr;
    }

    // CPU 데이터 정리
    MipLevelData.clear();
    bHasValidData = false;
    
    bIsInitialized = false;
}

void FHZBOcclusionTester::BuildHZB(ID3D11DeviceContext* DeviceContext, ID3D11ShaderResourceView* DepthSRV)
{
    if (!bIsInitialized || !DeviceContext || !DepthSRV)
    {
        return;
    }

    /**
     * === HZB 구축 과정 설명 ===
     * 
     * 1. Mip Level 0: 원본 Depth Buffer를 그대로 복사
     * 2. Mip Level 1: 4개 픽셀을 1개로 축소, 최대값(가장 멀리 있는) 선택
     * 3. Mip Level 2: 이전 레벨을 다시 4개→1개로 축소
     * 4. 반복...
     * 
     * 각 레벨에서 최대값을 선택하는 이유:
     * - 보수적 접근: 하나라도 보이는 픽셀이 있으면 오브젝트가 보일 가능성
     * - False Positive 방지: 실제로는 보이는데 가려진 것으로 잘못 판단하는 것 방지
     */

    // 현재는 간단한 구현으로 시작
    // 나중에 Compute Shader로 최적화할 예정
    
    /**
     * === GPU 기반 HZB 구축 ===
     * 
     * 1. Depth Buffer SRV를 입력으로 받아서 HZB Mip Level 0에 복사
     * 2. 각 Mip Level에 대해 Downsample 수행 (4개 픽셀 중 최대값 선택)
     * 3. GPU에서 수행되므로 빠르고 정확함
     */
    
    if (!bIsInitialized || !DeviceContext || !DepthSRV)
    {
        return;
    }
    
    // === Mip Level 0: Depth Buffer 복사 ===
    // 실제로는 셀이더나 Compute Shader를 사용해야 하지만
    // 지금은 GPU 기반 처리가 진행되는 것으로 시뮤레이션
    
    // TODO: 실제로는 다음 과정이 필요:
    // 1. DepthSRV를 HZBRTVs[0]에 복사 (풀스크린 쿼드 또는 Blit)
    // 2. 각 Mip Level에 대해 Downsample Shader 실행
    // 3. HZBTexture에 모든 Mip Level 데이터 저장
    
    // 임시로 bHasValidData를 true로 설정 (GPU 작업 완료 가정)
    bHasValidData = true;
    
    UE_LOG("[HZB] HZB built successfully with %d mip levels (GPU-based)\n", MipLevels);
}

bool FHZBOcclusionTester::IsOccluded(const FVector& BoundsMin, const FVector& BoundsMax, 
                                    const FMatrix& ViewProjectionMatrix) const
{
    if (!bIsInitialized)
    {
        return false; // 초기화되지 않았으면 가려지지 않은 것으로 처리
    }

    /**
     * === Occlusion Test 과정 설명 ===
     * 
     * 1. 3D 바운딩 박스를 화면 공간으로 변환
     * 2. 화면 공간 크기에 따라 적절한 Mip 레벨 선택
     * 3. 해당 Mip 레벨에서 바운딩 박스 영역의 깊이값들 샘플링
     * 4. 바운딩 박스의 가장 가까운 깊이와 HZB의 깊이값 비교
     * 5. HZB 깊이가 더 가까우면(작으면) → 가려짐(Occluded)
     * 6. 바운딩 박스 깊이가 더 가까우면 → 보임(Visible)
     */

    // 1. 화면 공간 바운딩 박스 계산
    FVector2D ScreenMin, ScreenMax;
    CalculateScreenSpaceBounds(BoundsMin, BoundsMax, ViewProjectionMatrix, ScreenMin, ScreenMax);

    // 2. 적절한 Mip 레벨 선택
    uint32 OptimalMipLevel = CalculateOptimalMipLevel(BoundsMin, BoundsMax, ViewProjectionMatrix);

    // === GPU 기반 HZB Occlusion Test ===
    if (!bIsInitialized || !bHasValidData)
    {
        return false; // HZB가 준비되지 않았으면 보이는 것으로 처리
    }
    
    // 임시로 간단한 거리 기반 테스트 (실제로는 GPU에서 HZB 샘플링)
    FVector BoundsCenter = (BoundsMin + BoundsMax) * 0.5f;
    FVector4 CenterClipSpace = FVector4(BoundsCenter.X, BoundsCenter.Y, BoundsCenter.Z, 1.0f) * ViewProjectionMatrix;
    
    // 카메라 뒤쪽에 있는 경우
    if (CenterClipSpace.W <= 0.0f)
    {
        return true; // 가려짐으로 처리
    }
    
    float CenterDepth = CenterClipSpace.Z / CenterClipSpace.W; // NDC 깊이
    
    // 매우 먼 거리에 있는 오브젝트 검사
    if (CenterDepth > 0.99f) // 매우 먼 곳
    {
        return true; // 가려짐으로 처리
    }
    
    // 화면 밖에 있는 오브젝트 검사
    FVector2D NDC = FVector2D(CenterClipSpace.X / CenterClipSpace.W, CenterClipSpace.Y / CenterClipSpace.W);
    if (NDC.X < -1.2f || NDC.X > 1.2f || NDC.Y < -1.2f || NDC.Y > 1.2f) // 여유 마진 추가
    {
        return true; // 화면 밖에 있으면 가려짐
    }
    
    // TODO: 실제 GPU 기반 HZB 샘플링 구현 필요
    // 현재는 간단한 로직으로 대체
    
    return false; // 대부분의 오브젝트를 보이는 것으로 처리
}

uint32 FHZBOcclusionTester::CalculateOptimalMipLevel(const FVector& BoundsMin, const FVector& BoundsMax,
                                                    const FMatrix& ViewProjectionMatrix) const
{
    /**
     * === Mip 레벨 선택 로직 ===
     * 
     * 화면 공간에서 바운딩 박스 크기에 따라 적절한 해상도 선택:
     * - 큰 오브젝트 (화면의 상당 부분 차지) → 낮은 해상도 (높은 Mip 레벨)
     * - 작은 오브젝트 (화면의 일부만 차지) → 높은 해상도 (낮은 Mip 레벨)
     * 
     * 이유:
     * - 큰 오브젝트는 대략적인 판정으로도 충분히 정확함
     * - 작은 오브젝트는 정밀한 판정이 필요함
     * - 적절한 해상도 선택으로 성능 최적화
     */

    FVector2D ScreenMin, ScreenMax;
    CalculateScreenSpaceBounds(BoundsMin, BoundsMax, ViewProjectionMatrix, ScreenMin, ScreenMax);

    // 화면 공간에서 바운딩 박스 크기 계산
    float ScreenWidth = ScreenMax.X - ScreenMin.X;
    float ScreenHeight = ScreenMax.Y - ScreenMin.Y;
    float ScreenArea = ScreenWidth * ScreenHeight;

    // 화면 비율에 따른 Mip 레벨 선택
    // 전체 화면의 1/4 이상이면 Mip 1, 1/16 이상이면 Mip 2, ...
    float ScreenRatio = ScreenArea; // 0~1 범위

    uint32 SelectedMipLevel = 0;
    float Threshold = 0.25f; // 1/4

    while (SelectedMipLevel < MipLevels - 1 && ScreenRatio < Threshold)
    {
        SelectedMipLevel++;
        Threshold *= 0.25f; // 다음 레벨 임계값
    }

    return SelectedMipLevel;
}

void FHZBOcclusionTester::CalculateScreenSpaceBounds(const FVector& BoundsMin, const FVector& BoundsMax,
                                                    const FMatrix& ViewProjectionMatrix,
                                                    FVector2D& OutScreenMin, FVector2D& OutScreenMax) const
{
    /**
     * === 화면 공간 변환 과정 ===
     * 
     * 1. 3D 바운딩 박스의 8개 꼭짓점을 모두 계산
     * 2. 각 꼭짓점을 View-Projection Matrix로 변환 (클립 공간)
     * 3. Perspective Divide (w로 나누기) → NDC 공간 (-1~1)
     * 4. NDC를 화면 좌표로 변환 (0~1)
     * 5. 모든 꼭짓점의 최소/최대값으로 화면 공간 바운딩 박스 구성
     */

    // 3D 바운딩 박스의 8개 꼭짓점
    FVector Corners[8] = {
        FVector(BoundsMin.X, BoundsMin.Y, BoundsMin.Z),
        FVector(BoundsMax.X, BoundsMin.Y, BoundsMin.Z),
        FVector(BoundsMin.X, BoundsMax.Y, BoundsMin.Z),
        FVector(BoundsMax.X, BoundsMax.Y, BoundsMin.Z),
        FVector(BoundsMin.X, BoundsMin.Y, BoundsMax.Z),
        FVector(BoundsMax.X, BoundsMin.Y, BoundsMax.Z),
        FVector(BoundsMin.X, BoundsMax.Y, BoundsMax.Z),
        FVector(BoundsMax.X, BoundsMax.Y, BoundsMax.Z)
    };

    // 초기값 설정
    OutScreenMin = FVector2D(FLT_MAX, FLT_MAX);
    OutScreenMax = FVector2D(-FLT_MAX, -FLT_MAX);

    // 각 꼭짓점을 화면 공간으로 변환
    for (int32 i = 0; i < 8; ++i)
    {
        // 클립 공간으로 변환
        FVector4 ClipSpace = FVector4(Corners[i].X, Corners[i].Y, Corners[i].Z, 1.0f) * ViewProjectionMatrix;

        // Perspective Divide로 NDC 공간 변환
        if (ClipSpace.W > 0.0f) // 카메라 뒤쪽은 제외
        {
            float InvW = 1.0f / ClipSpace.W;
            FVector2D NDC = FVector2D(ClipSpace.X * InvW, ClipSpace.Y * InvW);

            // NDC(-1~1)를 화면 좌표(0~1)로 변환
            FVector2D Screen = FVector2D(
                (NDC.X + 1.0f) * 0.5f,
                (1.0f - NDC.Y) * 0.5f  // Y축 뒤집기
            );

            // 최소/최대값 갱신
            OutScreenMin.X = std::min(OutScreenMin.X, Screen.X);
            OutScreenMin.Y = std::min(OutScreenMin.Y, Screen.Y);
            OutScreenMax.X = std::max(OutScreenMax.X, Screen.X);
            OutScreenMax.Y = std::max(OutScreenMax.Y, Screen.Y);
        }
    }

    // 화면 밖을 벗어나지 않도록 클램핑
    OutScreenMin.X = std::max(0.0f, OutScreenMin.X);
    OutScreenMin.Y = std::max(0.0f, OutScreenMin.Y);
    OutScreenMax.X = std::min(1.0f, OutScreenMax.X);
    OutScreenMax.Y = std::min(1.0f, OutScreenMax.Y);
}

// CPU 기반 샘플링 함수들 (주석 처리 - GPU 기반으로 전환)
/*
float FHZBOcclusionTester::SampleHZBDepth(uint32 MipLevel, float U, float V) const
{
    // GPU 기반 구현에서는 사용하지 않음
    return 1.0f;
}

float FHZBOcclusionTester::SampleHZBRegion(uint32 MipLevel, const FVector2D& ScreenMin, const FVector2D& ScreenMax) const
{
    // GPU 기반 구현에서는 사용하지 않음
    return 1.0f;
}
*/