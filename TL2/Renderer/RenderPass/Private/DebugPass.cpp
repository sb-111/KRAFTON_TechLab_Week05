#include "pch.h"
#include "../Public/DebugPass.h"

#include "CameraActor.h"
#include "FViewport.h"

// RenderCommand 헤더들
#include "SelectionManager.h"
#include "Renderer/SceneRenderer.h"
#include "Renderer/SceneView/Public/SceneView.h"
#include "Renderer\RenderCommand\Public\UpdateConstantBufferCommand.h"
#include "Renderer\RenderCommand\Public\UpdateHighlightBufferCommand.h"
#include "Renderer\RenderCommand\Public\SetViewModeCommand.h"
#include "Renderer\RenderCommand\Public\SetDepthStencilStateCommand.h"
#include "Renderer\RenderCommand\Public\SetBlendStateCommand.h"
#include "LineComponent.h"

// Debug 컴포넌트 헤더들
#include "../../../TextRenderComponent.h"
#include "../../../AABoundingBoxComponent.h"
#include "../../../OBoundingBoxComponent.h"
#include "../../../GizmoComponent.h"
#include "../../../GizmoArrowComponent.h"
#include "../../../GizmoRotateComponent.h"
#include "../../../GizmoScaleComponent.h"
#include "../../../Octree.h"
#include "Renderer/RenderCommand/Public/RHICommandList.h"
#include "RenderingStats.h"

FDebugPass::~FDebugPass()
{
    // Debug Pass 소멸자 - 필요한 경우 리소스 정리
}

void FDebugPass::Initialize()
{
    // DebugPass 초기화 작업
}

void FDebugPass::Cleanup()
{
    // DebugPass 정리 작업
}

void FDebugPass::Execute(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!View || !SceneRenderer) return;

    UWorld* World = View->GetWorld();
    if (!World) return;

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

    // ShowFlag 체크로 불필요한 처리 방지
    bool bNeedsLineRendering = World->IsShowFlagEnabled(EEngineShowFlags::SF_Grid) ||
                              World->IsShowFlagEnabled(EEngineShowFlags::SF_BoundingBoxes) ||
                              USelectionManager::GetInstance().HasSelection();
    
    bool bNeedsDebugComponents = World->IsShowFlagEnabled(EEngineShowFlags::SF_BillboardText);
    
    if (!bNeedsLineRendering && !bNeedsDebugComponents)
    {
        return; // 디버그 렌더링이 필요없으면 전체 스킵
    }

    // === 라인 배치 시작 ===
    if (bNeedsLineRendering)
    {
        BeginLineBatch();

        // === 그리드 렌더링 (라인 배치에 추가) ===
        if (World->IsShowFlagEnabled(EEngineShowFlags::SF_Grid))
        {
            RenderGrid(View, SceneRenderer);
        }

        // === 라인 배치 종료 (배치된 모든 라인들을 한번에 렌더링) ===
        EndLineBatch(FMatrix::Identity(), ViewMatrix, ProjectionMatrix);
    }

    // === 기즈모 렌더링 ===
    if (USelectionManager::GetInstance().HasSelection())
    {
        RenderGizmos(View, SceneRenderer);
    }

    // === Debug 컴포넌트들 렌더링 ===
    if (bNeedsDebugComponents)
    {
        RenderDebugComponents(View, SceneRenderer);
    }

    // CommandList는 SceneRenderer에서 Execute할 예정이므로 여기서는 호출하지 않음
}

void FDebugPass::BeginLineBatch()
{
    // 라인 배치 초기화 - 이전 배치 데이터 클리어
    BatchedStartPoints.clear();
    BatchedEndPoints.clear();
    BatchedColors.clear();
}

void FDebugPass::EndLineBatch(const FMatrix& ModelMatrix, const FMatrix& ViewMatrix,
                              const FMatrix& ProjectionMatrix)
{
    // 배치된 라인이 없으면 종료
    if (BatchedStartPoints.empty() || BatchedEndPoints.empty() || BatchedColors.empty())
        return;

    URHIDevice* RHI = FSceneRenderer::GetGlobalRHI();
    if (!RHI) return;

    // 배치된 모든 라인들을 한번에 렌더링
    RenderAllBatchedLines(ViewMatrix, ProjectionMatrix);
}

void FDebugPass::RenderGrid(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!View) return;

    UWorld* World = View->GetWorld();
    if (!World) return;

    URHIDevice* RHI = FSceneRenderer::GetGlobalRHI();
    if (!RHI) return;

    // 그리드 액터 찾기
    AGridActor* GridActor = World->GetGridActor();
    if (GridActor)
    {
        // GridActor의 LineComponent들을 처리
        RenderActorLines(GridActor, View, SceneRenderer);
    }

    // 모든 액터들의 LineComponent들을 처리
    const TArray<AActor*>& Actors = World->GetActors();
    for (AActor* Actor : Actors)
    {
        if (Actor && !Actor->GetActorHiddenInGame())
        {
            RenderActorLines(Actor, View, SceneRenderer);
        }
    }
}

void FDebugPass::RenderGizmos(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!View) return;

    UWorld* World = View->GetWorld();
    if (!World) return;

    // 기즈모 액터 찾기
    AGizmoActor* GizmoActor = World->GetGizmoActor();
    if (!GizmoActor) return;

    // 선택된 액터가 있을 때만 기즈모 렌더링
    if (!USelectionManager::GetInstance().HasSelection()) return;

    FRHICommandList* RHICmdList = SceneRenderer->GetCommandList();
    if (!RHICmdList) return;

    ACameraActor* Camera = View->GetCamera();
    FViewport* Viewport = View->GetViewport();
    if (!Camera || !Viewport) return;

    // 기즈모 컴포넌트들 가져오기 - 원래 AGizmoActor::Render() 방식 참고
    TArray<USceneComponent*>* Components = GizmoActor->GetGizmoComponents();
    if (!Components) return;

    float ViewportAspectRatio = static_cast<float>(Viewport->GetSizeX()) / static_cast<float>(Viewport->GetSizeY());
    if (Viewport->GetSizeY() == 0) ViewportAspectRatio = 1.0f;

    FMatrix ViewMatrix = Camera->GetViewMatrix();
    FMatrix ProjectionMatrix = Camera->GetProjectionMatrix(ViewportAspectRatio, Viewport);
    EViewModeIndex ViewModeIndex = World->GetViewModeIndex();

    // 기즈모 렌더링 상태 설정: 항상 앞에 보이도록
    RHICmdList->SetDepthStencilState(EComparisonFunc::Always);
    RHICmdList->SetBlendState(true);
    
    // 기즈모 컴포넌트들 렌더링 - 직접 색상 오버라이드 사용
    for (int32 i = 0; i < Components->Num(); ++i)
    {
        USceneComponent* Component = (*Components)[i];
        if (!Component) continue;

        // 컴포넌트 활성 상태 확인
        if (UActorComponent* ActorComp = Cast<UActorComponent>(Component))
        {
            if (!ActorComp->IsActive()) continue;
        }

        if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
        {
            uint32 currentAxis = i + 1; // 1=X(Red), 2=Y(Green), 3=Z(Blue)
            
            // 축에 따른 색상 설정
            FVector AxisColor(0.0f, 0.0f, 1.0f); // 기본: Z축 파란색
            switch (currentAxis)
            {
                case 1: // X축 - 빨간색
                    AxisColor = FVector(1.0f, 0.0f, 0.0f);
                    break;
                case 2: // Y축 - 초록색
                    AxisColor = FVector(0.0f, 1.0f, 0.0f);
                    break;
                case 3: // Z축 - 파란색
                    AxisColor = FVector(0.0f, 0.0f, 1.0f);
                    break;
            }

            // 호버링 상태 확인 (하이라이트 처리를 셰이더에서 처리하도록)
            bool bIsCurrentAxisHovering = (GizmoActor->GetGizmoAxis() == currentAxis && GizmoActor->GetbIsHovering());

            // 호버링 정보와 함께 렌더링 (노란색 하이라이트는 셰이더에서 처리)
            RHICmdList->DrawIndexedPrimitiveWithColorAndHovering(Primitive, ViewMatrix, ProjectionMatrix, AxisColor, bIsCurrentAxisHovering);
        }
    }

    // 기즈모 렌더링 완료 후 상태 복구
    RHICmdList->SetBlendState(false);
    RHICmdList->SetDepthStencilState(EComparisonFunc::LessEqual);
}

void FDebugPass::RenderActorLines(AActor* Actor, const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!Actor || !View || !SceneRenderer) return;
    
    // 액터의 LineComponent들을 찾아서 렌더링
    for (USceneComponent* Component : Actor->GetComponents())
    {
        if (!Component) continue;
        
        if (UActorComponent* ActorComp = Cast<UActorComponent>(Component))
        {
            if (!ActorComp->IsActive()) continue;
        }
        
        // LineComponent 처리
        if (ULineComponent* LineComp = Cast<ULineComponent>(Component))
        {
            if (LineComp->HasVisibleLines())
            {
                TArray<FVector> StartPoints, EndPoints;
                TArray<FVector4> Colors;
                
                LineComp->GetWorldLineData(StartPoints, EndPoints, Colors);
                AddLinesToBatch(StartPoints, EndPoints, Colors);
            }
        }
        
        // AABoundingBox 처리 - 여기서 함께 처리하여 선 배치에 포함
        UWorld* World = View->GetWorld();
        if (World && World->IsShowFlagEnabled(EEngineShowFlags::SF_BoundingBoxes))
        {
            if (UAABoundingBoxComponent* AABBComp = Cast<UAABoundingBoxComponent>(Component))
            {
                if (USelectionManager::GetInstance().GetSelectedActor() == Actor)
                {
                    TArray<FVector> Start;
                    TArray<FVector> End;
                    TArray<FVector4> Color;
                    
                    AABBComp->GetBoundingBoxLines(Start, End, Color);
                    AddLinesToBatch(Start, End, Color);
                }
            }
            else if (UOBoundingBoxComponent* OBBComp = Cast<UOBoundingBoxComponent>(Component))
            {
                if (USelectionManager::GetInstance().GetSelectedActor() == Actor)
                {
                    TArray<FVector> Start;
                    TArray<FVector> End;
                    TArray<FVector4> Color;
                    
                    OBBComp->GetBoundingBoxLines(Start, End, Color);
                    AddLinesToBatch(Start, End, Color);
                }
            }
        }
    }
}

void FDebugPass::AddLinesToBatch(const TArray<FVector>& StartPoints, const TArray<FVector>& EndPoints, const TArray<FVector4>& Colors)
{
    if (StartPoints.empty() || EndPoints.empty() || Colors.empty()) return;
    if (StartPoints.size() != EndPoints.size() || StartPoints.size() != Colors.size()) return;

    // 배치에 라인 데이터 추가
    for (size_t i = 0; i < StartPoints.size(); ++i)
    {
        BatchedStartPoints.push_back(StartPoints[i]);
        BatchedEndPoints.push_back(EndPoints[i]);
        BatchedColors.push_back(Colors[i]);
    }
}

void FDebugPass::RenderAllBatchedLines(const FMatrix& ViewMatrix, const FMatrix& ProjectionMatrix)
{
    if (BatchedStartPoints.empty() || BatchedEndPoints.empty() || BatchedColors.empty()) return;
    if (BatchedStartPoints.size() != BatchedEndPoints.size() || BatchedStartPoints.size() != BatchedColors.size()) return;

    URHIDevice* RHI = FSceneRenderer::GetGlobalRHI();
    if (!RHI) return;
    
    // 너무 적은 라인은 렌더링 스킵 (성능 최적화)
    if (BatchedStartPoints.size() < 2) return;

    // 구 Renderer Line 배치 방식을 RHI로 직접 구현
    // 1. 라인 셸이더 로드 및 바인드
    UShader* LineShader = UResourceManager::GetInstance().Load<UShader>("ShaderLine.hlsl", EVertexLayoutType::PositionColor);
    if (!LineShader)
    {
        return;
    }

    ID3D11DeviceContext* DeviceContext = RHI->GetDeviceContext();
    DeviceContext->VSSetShader(LineShader->GetVertexShader(), nullptr, 0);
    DeviceContext->PSSetShader(LineShader->GetPixelShader(), nullptr, 0);
    DeviceContext->IASetInputLayout(LineShader->GetInputLayout());

    // 2. 상수 버퍼 업데이트
    RHI->UpdateConstantBuffers(FMatrix::Identity(), ViewMatrix, ProjectionMatrix);

    // 3. 라인 데이터를 정점 버퍼로 생성
    std::vector<FVertexSimple> vertices;
    std::vector<uint32> indices;

    vertices.reserve(BatchedStartPoints.size() * 2);
    indices.reserve(BatchedStartPoints.size() * 2);

    for (size_t i = 0; i < BatchedStartPoints.size(); ++i)
    {
        uint32 startIndex = static_cast<uint32>(vertices.size());

        // 시작점과 끝점을 정점으로 추가
        FVertexSimple startVertex, endVertex;
        startVertex.Position = BatchedStartPoints[i];
        startVertex.Color = BatchedColors[i];
        endVertex.Position = BatchedEndPoints[i];
        endVertex.Color = BatchedColors[i];

        vertices.push_back(startVertex);
        vertices.push_back(endVertex);

        // 라인 인덱스 추가
        indices.push_back(startIndex);
        indices.push_back(startIndex + 1);
    }
    
    // 4. 동적 버퍼 생성 및 데이터 업로드
    ID3D11Buffer* vertexBuffer = nullptr;
    ID3D11Buffer* indexBuffer = nullptr;
    
    // 정점 버퍼 생성
    D3D11_BUFFER_DESC vbd = {};
    vbd.Usage = D3D11_USAGE_DYNAMIC;
    vbd.ByteWidth = static_cast<UINT>(sizeof(FVertexSimple) * vertices.size());
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    
    D3D11_SUBRESOURCE_DATA vinitData = {};
    vinitData.pSysMem = vertices.data();
    
    HRESULT hr = RHI->GetDevice()->CreateBuffer(&vbd, &vinitData, &vertexBuffer);
    if (FAILED(hr) || !vertexBuffer)
    {
        return;
    }
    
    // 인덱스 버퍼 생성
    D3D11_BUFFER_DESC ibd = {};
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.ByteWidth = static_cast<UINT>(sizeof(uint32) * indices.size());
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    ibd.CPUAccessFlags = 0;
    
    D3D11_SUBRESOURCE_DATA iinitData = {};
    iinitData.pSysMem = indices.data();
    
    hr = RHI->GetDevice()->CreateBuffer(&ibd, &iinitData, &indexBuffer);
    if (FAILED(hr) || !indexBuffer)
    {
        if (vertexBuffer) vertexBuffer->Release();
        return;
    }
    
    // 5. 버퍼 바인드 및 렌더링
    UINT stride = sizeof(FVertexSimple);
    UINT offset = 0;
    
    DeviceContext->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &offset);
    DeviceContext->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);
    DeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    
    // 6. DrawCall 실행!
    DeviceContext->DrawIndexed(static_cast<UINT>(indices.size()), 0, 0);
    
    // DrawCall 통계 추가 (라인 렌더링은 디버그 패스로 분류)
    URenderingStatsCollector::GetInstance().IncrementDebugPassDrawCalls();
    
    // 7. 리소스 정리
    if (vertexBuffer)
    {
        vertexBuffer->Release();
    }
    if (indexBuffer)
    {
        indexBuffer->Release();
    }
}

void FDebugPass::RenderDebugComponents(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!View || !SceneRenderer) return;

    UWorld* World = View->GetWorld();
    if (!World) return;

    FRHICommandList* RHICmdList = SceneRenderer->GetCommandList();
    if (!RHICmdList) return;

    // 뷰 매트릭스 계산
    ACameraActor* Camera = View->GetCamera();
    FViewport* Viewport = View->GetViewport();
    if (!Camera || !Viewport) return;

    float ViewportAspectRatio = static_cast<float>(Viewport->GetSizeX()) / static_cast<float>(Viewport->GetSizeY());
    if (Viewport->GetSizeY() == 0) ViewportAspectRatio = 1.0f;

    FMatrix ViewMatrix = Camera->GetViewMatrix();
    FMatrix ProjectionMatrix = Camera->GetProjectionMatrix(ViewportAspectRatio, Viewport);

    // 모든 액터들의 Debug 컴포넌트들을 처리
    const TArray<AActor*>& Actors = World->GetActors();
    for (AActor* Actor : Actors)
    {
        if (!Actor || Actor->GetActorHiddenInGame()) continue;

        for (USceneComponent* Component : Actor->GetComponents())
        {
            if (!Component) continue;

            if (UActorComponent* ActorComp = Cast<UActorComponent>(Component))
            {
                if (!ActorComp->IsActive()) continue;
            }

            // Text Render Component Show Flag 체크
            if (UTextRenderComponent* TextComp = Cast<UTextRenderComponent>(Component))
            {
                if (World->IsShowFlagEnabled(EEngineShowFlags::SF_BillboardText))
                {
                    if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(TextComp))
                    {
                        RHICmdList->DrawIndexedPrimitive(Primitive, ViewMatrix, ProjectionMatrix);
                    }
                }
                continue;
            }

            // AABB/OBB 처리는 이제 RenderActorLines에서 함께 처리하므로 여기서는 생략

            // 기즈모 컴포넌트들 (AGizmoActor 외에 개별 컴포넌트가 있을 경우)
            if (Cast<UGizmoComponent>(Component) ||
                Cast<UGizmoArrowComponent>(Component) ||
                Cast<UGizmoRotateComponent>(Component) ||
                Cast<UGizmoScaleComponent>(Component))
            {
                if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
                {
                    RHICmdList->DrawIndexedPrimitive(Primitive, ViewMatrix, ProjectionMatrix);
                }
            }
        }
    }
}

void FDebugPass::RenderOctreeBoxes(const FSceneView* View, FSceneRenderer* SceneRenderer)
{
    if (!View || !SceneRenderer) return;
    
    UWorld* World = View->GetWorld();
    if (!World) return;
    
    UOctree* Octree = World->GetOctree();
    if (!Octree) {
        UE_LOG("[DebugPass] Octree not found\n");
        return;
    }
    
    // 옥트리 박스는 그리드 플래그와 함께 표시 (디버그 목적으로 항상 보이도록)
    if (!World->IsShowFlagEnabled(EEngineShowFlags::SF_Grid)) {
        UE_LOG("[DebugPass] Grid show flag disabled, octree rendering skipped\n");
        return;
    }
    
    // 옥트리 노드들의 바운딩 박스를 재귀적으로 수집
    RenderOctreeNodeRecursive(Octree->GetRoot());
}

void FDebugPass::RenderOctreeNodeRecursive(FOctreeNode* Node)
{
    if (!Node) return;
    
    // 현재 노드의 바운딩 박스를 배치에 추가
    if (Node->AABoundingBoxComponent)
    {
        // 옥트리 박스는 노란색으로 설정
        Node->AABoundingBoxComponent->SetLineColor(FVector4(1.0f, 1.0f, 0.0f, 1.0f));
        
        TArray<FVector> Start;
        TArray<FVector> End;
        TArray<FVector4> Color;
        
        Node->AABoundingBoxComponent->GetBoundingBoxLines(Start, End, Color);
        
        // UE_LOG("[DebugPass] Adding octree node with %d lines\n", (int)Start.size());
        
        AddLinesToBatch(Start, End, Color);
    }
    
    // 자식 노드들을 재귀적으로 처리
    for (int i = 0; i < 8; ++i)
    {
        if (Node->Children[i])
        {
            RenderOctreeNodeRecursive(Node->Children[i]);
        }
    }
}
