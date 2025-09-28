#include "pch.h"
#include "../Public/BasePass.h"

#include "CameraActor.h"
#include "FViewport.h"
#include "../Public/RenderPass.h"
#include "../../SceneView/Public/SceneView.h"
#include "../../SceneRenderer.h"
#include "../../RenderCommand/Public/RHICommandList.h"
#include "../../../World.h"
#include "../../../RHIDevice.h"
#include "../../../SelectionManager.h"
#include "../../../FOcclusionCuller.h"

// Cast<> 템플릿을 위한 필요한 클래스 헤더들
#include "../../../StaticMeshActor.h"
#include "../../../GridActor.h"
#include "../../../TextRenderComponent.h"
#include "../../../AABoundingBoxComponent.h"
#include "../../../OBoundingBoxComponent.h"
#include "../../../GizmoComponent.h"
#include "../../../GizmoArrowComponent.h"
#include "../../../GizmoRotateComponent.h"
#include "../../../GizmoScaleComponent.h"
#include "../../../ActorComponent.h"
#include "../../../PrimitiveComponent.h"

FBasePass::~FBasePass()
{
}

void FBasePass::Initialize()
{
    // BasePass 초기화 작업
}

void FBasePass::Cleanup()
{
    // BasePass 정리 작업
}

void FBasePass::Execute(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!View || !SceneRenderer) return;

    UWorld* World = View->GetWorld();
    if (!World) {
        printf("[BasePass] World is null!\n");
        return;
    }

    FRHICommandList* RHICmdList = SceneRenderer->GetCommandList();
    if (!RHICmdList) return;

    // 뷰 매트릭스 계산
    ACameraActor* Camera = View->GetCamera();
    FViewport* Viewport = View->GetViewport();

    if (!Camera || !Viewport) return;

    float ViewportAspectRatio = static_cast<float>(Viewport->GetSizeX()) / static_cast<float>(
        Viewport->GetSizeY());
    if (Viewport->GetSizeY() == 0) ViewportAspectRatio = 1.0f;

    FMatrix ViewMatrix = Camera->GetViewMatrix();
    FMatrix ProjectionMatrix = Camera->GetProjectionMatrix(ViewportAspectRatio, Viewport);

    // 뉴 모드 설정 (CommandList로 처리)
    EViewModeIndex ViewModeIndex = View->GetViewModeIndex();
    // TODO: ViewMode Command 추가 예정
    
    FVector HighlightColor(1.0f, 1.0f, 1.0f);
    
    /**
     * === Occlusion Culling 수행 ===
     * 
     * BasePass 시작 전에 모든 액터들에 대해 HZB 기반 가시성 테스트 수행:
     * 1. 액터의 바운딩 박스를 화면 공간으로 변환
     * 2. 적절한 HZB Mip 레벨에서 깊이 비교
     * 3. 가려진 액터는 렌더링에서 제외
     */
    if (GOcclusionCuller && GOcclusionCuller->IsEnabled())
    {
        GOcclusionCuller->PerformOcclusionCulling(View, SceneRenderer);
    }

    // === 라인 배치 시작 ===
    // TODO: 라인 배치는 별도 RenderPass로 분리할 예정

    // === 일반 액터들 렌더링 ===
    // Primitives Show Flag 체크
    if (World->IsShowFlagEnabled(EEngineShowFlags::SF_Primitives))
    {
        const TArray<AActor*>& Actors = World->GetActors();
        int32 CulledCount = 0;
        int32 RenderedCount = 0;
        
        for (AActor* Actor : Actors)
        {
            if (!Actor) continue;
            if (Actor->GetActorHiddenInGame()) continue;

            // StaticMesh Show Flag 체크
            if (Cast<AStaticMeshActor>(Actor) && !World->IsShowFlagEnabled(
                EEngineShowFlags::SF_StaticMeshes))
                continue;
                
            // RenderActor 호출 및 결과 처리
            bool bWasRendered = RenderActor(Actor, View, RHICmdList, ViewMatrix, ProjectionMatrix, HighlightColor);
            
            if (bWasRendered)
            {
                RenderedCount++;
            }
            else
            {
                CulledCount++;
            }
        }
        
        // Frustum Culling 통계 출력 (프레임마다 출력하지 말고 주기적으로)
        static int32 FrameCount = 0;
        FrameCount++;
        if (FrameCount % 120 == 0) // 2초마다 출력 (60fps 기준)
        {
            int32 TotalActors = Actors.Num();
            if (TotalActors > 0)
            {
                UE_LOG("[BasePass] Frustum Culling Stats - Total: %d, Rendered: %d, Culled: %d (%.1f%%)\n", 
                         TotalActors, RenderedCount, CulledCount, (float)CulledCount * 100.0f / TotalActors);
            }
        }
    }

    // === 엔진 액터들 (그리드 등) 렌더링 ===
    const TArray<AActor*>& EngineActors = World->GetEngineActors();
    for (AActor* EngineActor : EngineActors)
    {
        if (!EngineActor) continue;
        if (EngineActor->GetActorHiddenInGame()) continue;

        // Grid Show Flag 체크
        if (Cast<AGridActor>(EngineActor) && !World->IsShowFlagEnabled(EEngineShowFlags::SF_Grid))
        {
            continue;
        }

        RenderActor(EngineActor, View, RHICmdList, ViewMatrix, ProjectionMatrix, HighlightColor);
    }
}

bool FBasePass::RenderActor(AActor* Actor, const FSceneView* View, FRHICommandList* RHICmdList,
                            const FMatrix& ViewMatrix, const FMatrix& ProjectionMatrix,
                            const FVector& HighlightColor)
{
    if (!Actor || !View || !RHICmdList)
    {
        return false; // 렌더링 실패
    }
    
    // === Occlusion Culling 체크 ===
    // HZB 기반 Occlusion Culling이 활성화되어 있는 경우 우선 체크
    if (GOcclusionCuller && GOcclusionCuller->IsEnabled())
    {
        if (GOcclusionCuller->IsActorOccluded(Actor, View))
        {
            return false; // Occlusion Culling에 의해 제외
        }
    }
    
    // === Frustum Culling 임시 비활성화 ===
    // 렌더링 문제 해결을 위해 임시로 Frustum Culling을 비활성화
    bool bShouldCull = false; // 항상 false로 설정
    
    
    // 바운딩 박스 기반 컬링 체크
    bool bFoundBoundingBox = false;
    for (USceneComponent* Component : Actor->GetComponents())
    {
        if (UAABoundingBoxComponent* AABBComp = Cast<UAABoundingBoxComponent>(Component))
        {
            const FBound* ActorBound = AABBComp->GetFBound();
            if (ActorBound)
            {
                // 기존 FFrustum::IsVisible 메서드 사용
                FBound MutableBound = *ActorBound;
                if (!View->GetFrustum().IsVisible(MutableBound))
                {
                    bShouldCull = true;
                }
                bFoundBoundingBox = true;
                break; // 첫 번째 바운딩 박스만 확인
            }
        }
    }
    
    // 바운딩 박스가 없는 경우 액터 위치 기준 컬링
    if (!bFoundBoundingBox)
    {
        FVector ActorLocation = Actor->GetActorLocation();
        // 점을 작은 AABB로 변환하여 컬링 체크
        FBound PointBound;
        const float Epsilon = 1.0f; // 액터는 좌표만 있으므로 약간 큰 영역으로 설정
        PointBound.Min = ActorLocation - FVector(Epsilon, Epsilon, Epsilon);
        PointBound.Max = ActorLocation + FVector(Epsilon, Epsilon, Epsilon);
        
        if (!View->GetFrustum().IsVisible(PointBound))
        {
            bShouldCull = true;
        }
    } 
    
    if (bShouldCull)
    {
        return false; // Frustum 외부에 있으므로 컬링
    }

    UWorld* World = View->GetWorld();

    // 선택 상태 확인
    bool bIsSelected = USelectionManager::GetInstance().IsActorSelected(Actor);

    // 하이라이트 상수 버퍼 업데이트 (CommandList로 처리)
    // TODO: UpdateHighlightBuffers Command 추가

    // 액터의 모든 컴포넌트 렌더링
    for (USceneComponent* Component : Actor->GetComponents())
    {
        if (!Component) continue;

        if (UActorComponent* ActorComp = Cast<UActorComponent>(Component))
        {
            if (!ActorComp->IsActive()) continue;
        }

        // Debug 관련 컴포넌트들은 DebugPass에서 처리
        if (Cast<UTextRenderComponent>(Component) ||
            Cast<UAABoundingBoxComponent>(Component) ||
            Cast<UOBoundingBoxComponent>(Component) ||
            Cast<UGizmoComponent>(Component) ||
            Cast<UGizmoArrowComponent>(Component) ||
            Cast<UGizmoRotateComponent>(Component) ||
            Cast<UGizmoScaleComponent>(Component))
        {
            continue; // DebugPass에서 처리
        }

        if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
        {
            RenderPrimitiveComponent(Primitive, View, RHICmdList, ViewMatrix, ProjectionMatrix);
        }
    }

    // 블렌드 스테이트 종료 (CommandList로 처리)
    RHICmdList->SetBlendState(false);
    
    return true; // 렌더링 성공
}

void FBasePass::RenderPrimitiveComponent(UPrimitiveComponent* Component, const FSceneView* View,
                                         FRHICommandList* RHICmdList, const FMatrix& ViewMatrix,
                                         const FMatrix& ProjectionMatrix)
{
    if (!Component || !View || !RHICmdList)
    {
        return;
    }

    // 뷰 모드 설정 (CommandList로 처리)
    // TODO: ViewMode Command 추가

    // Primitive Component 렌더링 (CommandList로 처리)
    RHICmdList->DrawIndexedPrimitive(Component, ViewMatrix, ProjectionMatrix);

    // 깊이 스텐실 상태 복원 (CommandList로 처리)
    RHICmdList->SetDepthStencilState(EComparisonFunc::LessEqual);
}
