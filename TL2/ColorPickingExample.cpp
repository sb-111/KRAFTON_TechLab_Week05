// World.cpp의 RenderViewports 함수에서 사용할 수 있는 통합 예시

// 기존 렌더링 루프 수정 예시
void UWorld::RenderViewportsWithColorPicking(ACameraActor* Camera, FViewport* Viewport, bool bEnableColorPicking)
{
    // ... 기존 초기화 코드 ...

    // ========== 1단계: 일반 렌더링 패스 ==========
    for (AActor* Actor : Actors)
    {
        if (!Actor) continue;
        if (Actor->GetActorHiddenInGame()) continue;

        // ... 절두체 컬링, 가시성 체크 등 기존 로직 ...

        // 기존 렌더링 수행
        for (USceneComponent* Component : Actor->GetComponents())
        {
            if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
            {
                Primitive->Render(Renderer, ViewMatrix, ProjectionMatrix);
            }
        }
    }

    // ========== 2단계: 컬러피킹 패스 (필요시에만) ==========
    if (bEnableColorPicking)
    {
        // 컬러피킹 렌더 상태 설정
        SetColorPickingRenderState(RHIDevice->GetDeviceContext());

        // 같은 Actor 루프 재사용!
        for (AActor* Actor : Actors)
        {
            if (!Actor) continue;
            if (Actor->GetActorHiddenInGame()) continue;

            // ... 같은 가시성 체크 로직 ...

            // 컬러피킹 렌더링 (UUID 기반)
            RenderActorForColorPicking(RHIDevice->GetDeviceContext(), Actor);
        }

        // 렌더 상태 복원
        RestoreOriginalRenderState(RHIDevice->GetDeviceContext());
    }
}

// 마우스 클릭 처리 함수
AActor* UWorld::HandleMouseClick(int MouseX, int MouseY)
{
    // 컬러피킹 텍스처에서 UUID 읽기
    uint32_t ClickedUUID = 0;
    if (ReadColorUUIDAt(RHIDevice->GetDeviceContext(), MouseX, MouseY, ClickedUUID))
    {
        // UUID로 Actor 찾기
        return GetActorByUUID(Actors, ClickedUUID);
    }
    return nullptr;
}

// 사용 예시
void UWorld::OnMouseClickEvent(int MouseX, int MouseY)
{
    // 1. 컬러피킹이 활성화된 렌더링 수행
    RenderViewportsWithColorPicking(CurrentCamera, CurrentViewport, true);

    // 2. 클릭된 Actor 찾기
    AActor* ClickedActor = HandleMouseClick(MouseX, MouseY);

    if (ClickedActor)
    {
        UE_LOG("Clicked Actor: %s (UUID: %u)",
               ClickedActor->GetName().c_str(),
               ClickedActor->UUID);

        // 선택 상태 업데이트
        SelectionManager.SetSelectedActor(ClickedActor);
    }
    else
    {
        UE_LOG("Clicked on background");
        SelectionManager.ClearSelection();
    }
}