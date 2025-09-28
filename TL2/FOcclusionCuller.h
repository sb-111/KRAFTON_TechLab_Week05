#pragma once
#include "pch.h"
#include "HZBOcclusionTester.h"
#include "UEContainer.h"
#include "Vector.h"

// Forward Declarations
class FSceneView;
class FSceneRenderer;
class AActor;

/**
 * FOcclusionCuller - 언리얼 엔진 스타일의 Occlusion Culling 매니저
 * 
 * 역할:
 * 1. HZB (Hierarchical Z-Buffer) 관리
 * 2. 액터별 Occlusion 상태 추적
 * 3. Render Pass간 Occlusion 정보 공유
 * 4. 프레임별 Culling 통계 관리
 */
class FOcclusionCuller
{
public:
    FOcclusionCuller();
    ~FOcclusionCuller();

    /** === 초기화 및 정리 === */
    bool Initialize(uint32 ScreenWidth, uint32 ScreenHeight);
    void Cleanup();

    /** === Render Pass 통합 === */
    // DepthPrePass 완료 후 호출: HZB 구축
    void OnDepthPrePassCompleted(const FSceneView* View, FSceneRenderer* SceneRenderer);
    
    // BasePass 시작 전 호출: 액터들의 가시성 테스트
    void PerformOcclusionCulling(const FSceneView* View, FSceneRenderer* SceneRenderer);
    
    /** === 가시성 쿼리 === */
    // 액터가 가려져 있는지 확인 (BasePass에서 사용)
    bool IsActorOccluded(AActor* Actor, const FSceneView* View) const;
    
    // 바운딩 박스가 가려져 있는지 직접 테스트
    bool IsBoundsOccluded(const FVector& BoundsMin, const FVector& BoundsMax, 
                         const FMatrix& ViewProjectionMatrix) const;

    /** === 통계 및 디버깅 === */
    struct FOcclusionStats
    {
        uint32 TotalActors;           // 전체 액터 수
        uint32 OccludedActors;        // 가려진 액터 수  
        uint32 VisibleActors;         // 보이는 액터 수
        float CullingTimeMS;          // Culling 소요 시간 (ms)
        uint32 HZBBuildTimeMS;        // HZB 구축 시간 (ms)
        
        float GetCullRatio() const { return TotalActors > 0 ? (float)OccludedActors / TotalActors : 0.0f; }
    };
    
    const FOcclusionStats& GetStats() const { return CurrentStats; }
    void ResetStats();

    /** === 설정 === */
    void SetEnabled(bool bInEnabled) { bEnabled = bInEnabled; }
    bool IsEnabled() const { return bEnabled && HZBTester.IsValid(); }

private:
    /** === HZB 관리 === */
    FHZBOcclusionTester HZBTester;              // HZB 구축 및 테스트 담당
    
    /** === 액터별 Occlusion 상태 === */
    TMap<AActor*, bool> ActorOcclusionState;    // 액터별 가려짐 상태 (true = occluded)
    TArray<AActor*> PreviouslyVisibleActors;    // 이전 프레임에서 보였던 액터들
    
    /** === 통계 === */
    FOcclusionStats CurrentStats;
    FOcclusionStats PreviousStats;
    
    /** === 설정 === */
    bool bEnabled;                              // Occlusion Culling 활성화 여부
    bool bUseTemporalCoherence;                 // 시간적 일관성 사용 (이전 프레임 결과 활용)
    
    /** === 헬퍼 함수 === */
    // 액터의 바운딩 박스 계산
    void CalculateActorBounds(AActor* Actor, FVector& OutBoundsMin, FVector& OutBoundsMax) const;
    
    // 시간적 일관성을 활용한 스마트 테스트
    bool ShouldTestActor(AActor* Actor) const;
    
    // 통계 업데이트
    void UpdateStats(uint32 TotalActors, uint32 OccludedActors, float CullingTime, float HZBTime);
};

/**
 * 전역 Occlusion Culler 인스턴스
 * SceneRenderer에서 접근 가능하도록 전역 제공
 */
extern FOcclusionCuller* GOcclusionCuller;