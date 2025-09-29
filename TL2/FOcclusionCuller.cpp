#include "pch.h"
#include "FOcclusionCuller.h"
#include "Renderer/SceneView/Public/SceneView.h"
#include "Renderer/SceneRenderer.h"
#include "World.h"
#include "Actor.h"
#include "AABoundingBoxComponent.h"
#include "OBoundingBoxComponent.h"
#include "RHIDevice.h"
#include "CameraActor.h"
#include "FViewport.h"
#include <chrono>

// 전역 Occlusion Culler 인스턴스
FOcclusionCuller* GOcclusionCuller = nullptr;

FOcclusionCuller::FOcclusionCuller()
    : bEnabled(false) // 임시로 비활성화
    , bUseTemporalCoherence(true)
{
    // 통계 초기화
    ResetStats();
}

FOcclusionCuller::~FOcclusionCuller()
{
    Cleanup();
}

bool FOcclusionCuller::Initialize(uint32 ScreenWidth, uint32 ScreenHeight)
{
    if (ScreenWidth == 0 || ScreenHeight == 0)
    {
        UE_LOG("FOcclusionCuller: Invalid screen dimensions %dx%d\n", ScreenWidth, ScreenHeight);
        return false;
    }

    Cleanup(); // 이전 리소스 정리

    // HZB Tester 초기화
    URHIDevice* RHI = FSceneRenderer::GetGlobalRHI();
    if (!RHI)
    {
        UE_LOG("FOcclusionCuller: No RHI device available\n");
        return false;
    }

    if (!HZBTester.Initialize(RHI->GetDevice(), ScreenWidth, ScreenHeight))
    {
        UE_LOG("FOcclusionCuller: Failed to initialize HZB Tester\n");
        return false;
    }

    bEnabled = true;
    UE_LOG("FOcclusionCuller: Initialized for %dx%d screen\n", ScreenWidth, ScreenHeight);
    
    return true;
}

void FOcclusionCuller::Cleanup()
{
    HZBTester.Cleanup();
    ActorOcclusionState.clear();
    PreviouslyVisibleActors.Empty();
    bEnabled = false;
}

void FOcclusionCuller::OnDepthPrePassCompleted(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!IsEnabled() || !View || !SceneRenderer)
    {
        return;
    }

    /**
     * === DepthPrePass 완료 후 HZB 구축 ===
     * 
     * 이 시점에서:
     * 1. Depth Buffer에 모든 불투명 오브젝트들의 깊이 정보가 저장됨
     * 2. 이 깊이 정보를 기반으로 HZB Mip-Map 생성
     * 3. BasePass에서 사용할 수 있도록 준비
     */

    auto startTime = std::chrono::high_resolution_clock::now();

    URHIDevice* RHI = FSceneRenderer::GetGlobalRHI();
    if (!RHI)
    {
        return;
    }

    // 현재 Depth Buffer의 SRV를 가져와서 HZB 구축
    ID3D11ShaderResourceView* DepthSRV = RHI->GetDepthBufferSRV();
    if (DepthSRV)
    {
        HZBTester.BuildHZB(RHI->GetDeviceContext(), DepthSRV);
    }
    else
    {
        UE_LOG("[FOcclusionCuller] DepthSRV is null, cannot build HZB\n");
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    float buildTimeMS = std::chrono::duration<float, std::milli>(endTime - startTime).count();
    
    CurrentStats.HZBBuildTimeMS = static_cast<uint32>(buildTimeMS);
    
    UE_LOG("[FOcclusionCuller] HZB built in %.2fms\n", buildTimeMS);
}

void FOcclusionCuller::PerformOcclusionCulling(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!IsEnabled() || !View || !SceneRenderer)
    {
        return;
    }

    /**
     * === Occlusion Culling 수행 ===
     * 
     * BasePass 시작 전에 모든 액터들을 테스트:
     * 1. 각 액터의 바운딩 박스 계산
     * 2. HZB를 사용해서 가시성 테스트
     * 3. 결과를 ActorOcclusionState에 저장
     * 4. BasePass에서 IsActorOccluded() 호출 시 빠른 조회 가능
     */

    auto startTime = std::chrono::high_resolution_clock::now();

    UWorld* World = View->GetWorld();
    if (!World)
    {
        return;
    }

    // View-Projection Matrix 계산
    ACameraActor* Camera = View->GetCamera();
    FViewport* Viewport = View->GetViewport();
    if (!Camera || !Viewport)
    {
        return;
    }

    float AspectRatio = static_cast<float>(Viewport->GetSizeX()) / static_cast<float>(Viewport->GetSizeY());
    if (Viewport->GetSizeY() == 0) AspectRatio = 1.0f;

    FMatrix ViewMatrix = Camera->GetViewMatrix();
    FMatrix ProjectionMatrix = Camera->GetProjectionMatrix(AspectRatio, Viewport);
    FMatrix ViewProjectionMatrix = ViewMatrix * ProjectionMatrix;

    // 통계 초기화
    uint32 TotalActors = 0;
    uint32 OccludedActors = 0;

    // 이전 프레임 상태 백업
    PreviouslyVisibleActors.Empty();

    // 모든 액터들에 대해 Occlusion Test 수행
    const TArray<AActor*>& Actors = World->GetActors();
    for (AActor* Actor : Actors)
    {
        if (!Actor || Actor->GetActorHiddenInGame())
        {
            continue;
        }

        TotalActors++;

        // 시간적 일관성 활용: 이전 프레임에서 보였던 액터는 우선 테스트
        bool bShouldTest = ShouldTestActor(Actor);
        if (!bShouldTest)
        {
            // 이전 상태 유지
            continue;
        }

        // 액터의 바운딩 박스 계산
        FVector BoundsMin, BoundsMax;
        CalculateActorBounds(Actor, BoundsMin, BoundsMax);

        // HZB 기반 가시성 테스트
        bool bIsOccluded = HZBTester.IsOccluded(BoundsMin, BoundsMax, ViewProjectionMatrix);
        
        // 결과 저장
        ActorOcclusionState[Actor] = bIsOccluded;
        
        if (bIsOccluded)
        {
            OccludedActors++;
        }
        else
        {
            PreviouslyVisibleActors.Add(Actor);
        }
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    float cullingTimeMS = std::chrono::duration<float, std::milli>(endTime - startTime).count();

    // 통계 업데이트
    UpdateStats(TotalActors, OccludedActors, cullingTimeMS, static_cast<float>(CurrentStats.HZBBuildTimeMS));
}

bool FOcclusionCuller::IsActorOccluded(AActor* Actor, const FSceneView* View) const
{
    if (!IsEnabled() || !Actor)
    {
        return false; // 비활성화되었거나 잘못된 액터는 보이는 것으로 처리
    }

    // ActorOcclusionState에서 결과 조회
    auto Found = ActorOcclusionState.Find(Actor);
    if (Found)
    {
        return *Found; // 저장된 결과 반환
    }

    // 테스트되지 않은 액터는 보이는 것으로 처리
    return false;
}

bool FOcclusionCuller::IsBoundsOccluded(const FVector& BoundsMin, const FVector& BoundsMax, 
                                       const FMatrix& ViewProjectionMatrix) const
{
    if (!IsEnabled())
    {
        return false;
    }

    return HZBTester.IsOccluded(BoundsMin, BoundsMax, ViewProjectionMatrix);
}

void FOcclusionCuller::ResetStats()
{
    CurrentStats.TotalActors = 0;
    CurrentStats.OccludedActors = 0;
    CurrentStats.VisibleActors = 0;
    CurrentStats.CullingTimeMS = 0.0f;
    CurrentStats.HZBBuildTimeMS = 0;
}

void FOcclusionCuller::CalculateActorBounds(AActor* Actor, FVector& OutBoundsMin, FVector& OutBoundsMax) const
{
    if (!Actor)
    {
        OutBoundsMin = OutBoundsMax = FVector(0.0f, 0.0f, 0.0f);
        return;
    }

    /**
     * === 액터 바운딩 박스 계산 ===
     * 
     * 1. AABoundingBoxComponent가 있으면 그것을 사용
     * 2. 없으면 액터 위치 기반으로 작은 박스 생성
     * 3. 모든 컴포넌트의 바운딩 박스를 합산할 수도 있음
     */

    bool bFoundBounds = false;

    // AABoundingBoxComponent 찾기
    for (USceneComponent* Component : Actor->GetComponents())
    {
        if (UAABoundingBoxComponent* AABBComp = Cast<UAABoundingBoxComponent>(Component))
        {
            const FBound* ActorBound = AABBComp->GetFBound();
            if (ActorBound)
            {
                OutBoundsMin = ActorBound->Min;
                OutBoundsMax = ActorBound->Max;
                bFoundBounds = true;
                break;
            }
        }
        else if (UOBoundingBoxComponent* OBBComp = Cast<UOBoundingBoxComponent>(Component))
        {
            // OBB의 경우 AABB로 변환 필요
            // TODO: OBB → AABB 변환 구현
            bFoundBounds = true;
            break;
        }
    }

    // 바운딩 박스를 찾지 못한 경우 액터 위치 기반 생성
    if (!bFoundBounds)
    {
        FVector ActorLocation = Actor->GetActorLocation();
        const float DefaultSize = 1.0f; // 기본 크기
        
        OutBoundsMin = ActorLocation - FVector(DefaultSize);
        OutBoundsMax = ActorLocation + FVector(DefaultSize);
    }
}

bool FOcclusionCuller::ShouldTestActor(AActor* Actor) const
{
    if (!Actor)
    {
        return false;
    }

    /**
     * === 시간적 일관성 활용 ===
     * 
     * 성능 최적화를 위해 모든 액터를 매 프레임 테스트하지 않음:
     * 1. 이전 프레임에서 가려진 액터는 몇 프레임 건너뛰기
     * 2. 이전 프레임에서 보였던 액터는 우선 테스트
     * 3. 카메라가 많이 움직인 경우는 모두 다시 테스트
     */

    if (!bUseTemporalCoherence)
    {
        return true; // 시간적 일관성 사용 안 함 → 항상 테스트
    }

    // 이전 프레임에서 보였던 액터는 우선 테스트
    if (PreviouslyVisibleActors.Contains(Actor))
    {
        return true;
    }

    // 이전 프레임에서 가려진 액터는 확률적으로 테스트
    // (실제로는 카메라 움직임, 오브젝트 움직임 등을 고려해야 함)
    static int32 FrameCounter = 0;
    FrameCounter++;
    
    // 매 4프레임마다 가려진 액터들도 다시 테스트
    return (FrameCounter % 4 == 0);
}

void FOcclusionCuller::UpdateStats(uint32 TotalActors, uint32 OccludedActors, float CullingTime, float HZBTime)
{
    CurrentStats.TotalActors = TotalActors;
    CurrentStats.OccludedActors = OccludedActors;
    CurrentStats.VisibleActors = TotalActors - OccludedActors;
    CurrentStats.CullingTimeMS = CullingTime;
    CurrentStats.HZBBuildTimeMS = static_cast<uint32>(HZBTime);

    // 주기적으로 통계 출력 (2초마다)
    static int32 StatFrameCounter = 0;
    StatFrameCounter++;
    
    if (StatFrameCounter % 120 == 0) // 60fps 기준 2초
    {
        if (TotalActors > 0)
        {
            UE_LOG("[FOcclusionCuller] Stats - Total: %d, Occluded: %d (%.1f%%), Culling: %.2fms, HZB: %dms\n",
                TotalActors, OccludedActors, GetStats().GetCullRatio() * 100.0f, 
                CullingTime, HZBTime);
        }
    }
}