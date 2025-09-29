#include "pch.h"
#include "SceneRenderer.h"

#include "RenderPass/Public/BasePass.h"
#include "RenderPass/Public/DepthPrePass.h"
#include "RenderPass/Public/DebugPass.h"
#include "RenderPass/Public/RenderPass.h"
#include "SceneView/Public/SceneView.h"
#include "SceneViewFamily/Public/SceneViewFamily.h"
#include "RenderCommand/Public/RHICommandList.h"
#include "FOcclusionCuller.h"

// 전역 RHI 인스턴스
D3D11RHI* FSceneRenderer::GlobalRHI = nullptr;

FSceneRenderer* FSceneRenderer::CreateSceneRenderer(const FSceneViewFamily& InViewFamily)
{
    return new FSceneRenderer(InViewFamily);
}

FSceneRenderer::FSceneRenderer(const FSceneViewFamily& InViewFamily)
    : ViewFamily(&InViewFamily)
    , CommandList(nullptr)
{
    // RenderCommandList 생성
    if (GlobalRHI)
    {
        CommandList = new FRHICommandList(GlobalRHI);
    }
    
    // 전역 Occlusion Culler 초기화 (한 번만 수행)
    if (!GOcclusionCuller && GlobalRHI)
    {
        GOcclusionCuller = new FOcclusionCuller();
        // 기본 해상도로 초기화 (나중에 실제 해상도로 재초기화될 예정)
        GOcclusionCuller->Initialize(1920, 1080);
        UE_LOG("[SceneRenderer] Global Occlusion Culler initialized\n");
    }
    
    CreateDefaultRenderPasses();
}

FSceneRenderer::~FSceneRenderer()
{
    Cleanup();
}

void FSceneRenderer::Render()
{
    if (!ViewFamily || !ViewFamily->IsValid() || !GlobalRHI)
    {
        return;
    }

    // ViewFamily에서 Views 추출
    const TArray<FSceneView*>& Views = ViewFamily->GetViews();

    for (FSceneView* SceneView : Views)
    {
        if (SceneView)
        {
            RenderView(SceneView);
        }
    }
}

void FSceneRenderer::RenderView(const FSceneView* InSceneView)
{
    if (!InSceneView || !CommandList)
    {
        return;
    }

    // CommandList 초기화
    CommandList->Clear();
    
    // 각 렌더 패스 실행
    for (IRenderPass* Pass : RenderPasses)
    {
        if (Pass && Pass->IsEnabled())
        {
            Pass->Execute(InSceneView, this);
        }
    }
    
    // Material별 정렬을 통한 Context Switching 최소화된 실행
    CommandList->ExecuteWithMaterialSorting();
}

void FSceneRenderer::Cleanup()
{
    for (IRenderPass* Pass : RenderPasses)
    {
        if (Pass)
        {
            Pass->Cleanup();
            delete Pass;
        }
    }

    RenderPasses.Empty();
    
    // CommandList 정리
    if (CommandList)
    {
        delete CommandList;
        CommandList = nullptr;
    }
}

void FSceneRenderer::CreateDefaultRenderPasses()
{
    // 기본 렌더 패스들 생성 및 초기화
    FDepthPrePass* DepthPass = new FDepthPrePass();
    DepthPass->Initialize();
    RenderPasses.Add(DepthPass);

    FBasePass* BasePass = new FBasePass();
    BasePass->Initialize();
    RenderPasses.Add(BasePass);

    FDebugPass* DebugPass = new FDebugPass();
    DebugPass->Initialize();
    RenderPasses.Add(DebugPass);
}
