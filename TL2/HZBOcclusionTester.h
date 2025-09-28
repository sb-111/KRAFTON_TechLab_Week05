#pragma once
#include "pch.h"
#include <d3d11.h>
#include "Vector.h"
#include "UEContainer.h"

/**
 * Hierarchical Z-Buffer Occlusion Tester
 * 언리얼 엔진의 FHZBOcclusionTester를 모방
 * 
 * HZB 원리:
 * 1. Depth Buffer를 Mip-Map 형태로 축소 (각 레벨은 1/4 크기)
 * 2. 각 픽셀은 4개 자식 픽셀 중 최대 깊이값(가장 멀리 있는) 저장
 * 3. 오브젝트 바운딩 박스를 적절한 mip 레벨에서 테스트
 * 4. 큰 오브젝트는 낮은 해상도에서, 작은 오브젝트는 높은 해상도에서 테스트
 */
class FHZBOcclusionTester
{
public:
    FHZBOcclusionTester();
    ~FHZBOcclusionTester();

    /** === 초기화 및 정리 === */
    bool Initialize(ID3D11Device* Device, uint32 InWidth, uint32 InHeight);
    void Cleanup();

    /** === HZB 생성 === */
    // Depth Buffer에서 HZB Mip-Map 생성
    void BuildHZB(ID3D11DeviceContext* DeviceContext, ID3D11ShaderResourceView* DepthSRV);
    
    /** === Occlusion Test === */
    // 바운딩 박스가 가려져 있는지 테스트
    bool IsOccluded(const FVector& BoundsMin, const FVector& BoundsMax, 
                   const FMatrix& ViewProjectionMatrix) const;
    
    /** === 리소스 접근 === */
    ID3D11ShaderResourceView* GetHZBTextureSRV() const { return HZBTextureSRV; }
    uint32 GetMipLevels() const { return MipLevels; }
    
    /** === 상태 확인 === */
    bool IsValid() const { return HZBTexture != nullptr; }

private:
    /** === HZB 리소스 === */
    ID3D11Texture2D* HZBTexture;              // HZB Mip-Map 텍스처
    ID3D11ShaderResourceView* HZBTextureSRV;  // 셰이더에서 읽기용
    ID3D11RenderTargetView** HZBRTVs;         // 각 Mip 레벨별 RTV
    
    /** === HZB 속성 === */
    uint32 Width, Height;                     // 원본 해상도
    uint32 MipLevels;                         // Mip 레벨 수
    
    /** === 셰이더 === */
    ID3D11VertexShader* HZBVertexShader;      // HZB 생성용 VS
    ID3D11PixelShader* HZBPixelShader;        // HZB 생성용 PS
    ID3D11ComputeShader* HZBComputeShader;    // HZB 생성용 CS (더 빠름)
    
    /** === 헬퍼 함수 === */
    // 바운딩 박스에 적합한 Mip 레벨 계산
    uint32 CalculateOptimalMipLevel(const FVector& BoundsMin, const FVector& BoundsMax,
                                   const FMatrix& ViewProjectionMatrix) const;
    
    // 화면 공간 바운딩 박스 계산
    void CalculateScreenSpaceBounds(const FVector& BoundsMin, const FVector& BoundsMax,
                                   const FMatrix& ViewProjectionMatrix,
                                   FVector2D& OutScreenMin, FVector2D& OutScreenMax) const;
    
    // HZB 텍스처에서 깊이값 샘플링 (CPU 기반 임시 구현)
    float SampleHZBDepth(uint32 MipLevel, float U, float V) const;
    
    // 특정 영역에서 최대 깊이값 샘플링
    float SampleHZBRegion(uint32 MipLevel, const FVector2D& ScreenMin, const FVector2D& ScreenMax) const;
    
    bool bIsInitialized;
    
    // CPU 기반 샘플링을 위한 임시 데이터 (실제로는 GPU에서 처리해야 함)
    mutable std::vector<std::vector<float>> MipLevelData; // 각 Mip 레벨별 깊이 데이터
    mutable bool bHasValidData;
};
