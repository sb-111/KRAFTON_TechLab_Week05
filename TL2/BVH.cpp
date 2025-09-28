#include "pch.h"
#include "BVH.h"
#include "StaticMeshActor.h"
#include "Picking.h"
#include "PickingTimer.h"
#include "UI/GlobalConsole.h"
#include <algorithm>
#include <cfloat>

// ==============================
// FMeshBVH Implementation (BLAS)
// ==============================

void FMeshBVH::BuildFromTriangles(const TArray<FVector>& Vertices, const TArray<int>& Indices)
{
    Triangles.Empty();
    TriangleIndices.Empty();
    Nodes.Empty();

    if (Indices.Num() % 3 != 0) return; // 삼각형이 아님

    // 삼각형 데이터 생성
    int TriangleCount = Indices.Num() / 3;
    Triangles.Reserve(TriangleCount);
    TriangleIndices.Reserve(TriangleCount);

    for (int i = 0; i < TriangleCount; ++i)
    {
        FVector V0 = Vertices[Indices[i * 3 + 0]];
        FVector V1 = Vertices[Indices[i * 3 + 1]];
        FVector V2 = Vertices[Indices[i * 3 + 2]];

        Triangles.Add(FTriangleBounds(V0, V1, V2));
        TriangleIndices.Add(i);
    }

    if (Triangles.Num() == 0) return;

    // BVH 구축
    Nodes.Reserve(Triangles.Num() * 2);
    BuildRecursive(0, Triangles.Num());
}

int FMeshBVH::BuildRecursive(int FirstTriangle, int TriangleCount)
{
    int NodeIndex = Nodes.Num();
    FMeshBVHNode NewNode;
    Nodes.Add(NewNode);
    FMeshBVHNode& Node = Nodes[NodeIndex];

    // 경계 박스 계산
    if (TriangleCount > 0)
    {
        Node.BoundingBox = Triangles[TriangleIndices[FirstTriangle]].Bounds;
        for (int i = 1; i < TriangleCount; ++i)
        {
            int TriIndex = TriangleIndices[FirstTriangle + i];
            const FBound& TriBounds = Triangles[TriIndex].Bounds;

            Node.BoundingBox.Min.X = FMath::Min(Node.BoundingBox.Min.X, TriBounds.Min.X);
            Node.BoundingBox.Min.Y = FMath::Min(Node.BoundingBox.Min.Y, TriBounds.Min.Y);
            Node.BoundingBox.Min.Z = FMath::Min(Node.BoundingBox.Min.Z, TriBounds.Min.Z);

            Node.BoundingBox.Max.X = FMath::Max(Node.BoundingBox.Max.X, TriBounds.Max.X);
            Node.BoundingBox.Max.Y = FMath::Max(Node.BoundingBox.Max.Y, TriBounds.Max.Y);
            Node.BoundingBox.Max.Z = FMath::Max(Node.BoundingBox.Max.Z, TriBounds.Max.Z);
        }
    }

    // 리프 조건
    if (TriangleCount <= MaxTrianglesPerLeaf)
    {
        Node.FirstTriangle = FirstTriangle;
        Node.TriangleCount = TriangleCount;
        return NodeIndex;
    }

    // 분할 (간단한 중간 분할)
    int SplitIndex = FirstTriangle + TriangleCount / 2;
    int LeftCount = SplitIndex - FirstTriangle;
    int RightCount = TriangleCount - LeftCount;

    if (LeftCount == 0 || RightCount == 0)
    {
        Node.FirstTriangle = FirstTriangle;
        Node.TriangleCount = TriangleCount;
        return NodeIndex;
    }

    // 자식 노드 생성
    Node.LeftChild = BuildRecursive(FirstTriangle, LeftCount);
    Node.RightChild = BuildRecursive(SplitIndex, RightCount);

    return NodeIndex;
}

bool FMeshBVH::Intersect(const FVector& RayOrigin, const FVector& RayDirection, float& OutDistance) const
{
    if (Nodes.Num() == 0) return false;

    OutDistance = FLT_MAX;
    return IntersectNode(0, RayOrigin, RayDirection, OutDistance);
}

// 🚀 월드 Ray를 로컬로 변환해서 교차 검사 (메모리 최적화)
bool FMeshBVH::IntersectWorldRay(const FVector& WorldRayOrigin, const FVector& WorldRayDirection,
                                 const FMatrix& WorldMatrix, float& OutDistance) const
{
    if (Nodes.Num() == 0) return false;

    // Ray를 로컬 좌표계로 변환
    FMatrix InverseMatrix = WorldMatrix.InverseAffine();

    // Origin 변환 (Point - w=1.0으로 평행이동 포함)
    FVector4 WorldOrigin4(WorldRayOrigin.X, WorldRayOrigin.Y, WorldRayOrigin.Z, 1.0f);
    FVector4 LocalOrigin4;
    LocalOrigin4.X = WorldOrigin4.X * InverseMatrix.M[0][0] + WorldOrigin4.Y * InverseMatrix.M[1][0] + WorldOrigin4.Z * InverseMatrix.M[2][0] + WorldOrigin4.W * InverseMatrix.M[3][0];
    LocalOrigin4.Y = WorldOrigin4.X * InverseMatrix.M[0][1] + WorldOrigin4.Y * InverseMatrix.M[1][1] + WorldOrigin4.Z * InverseMatrix.M[2][1] + WorldOrigin4.W * InverseMatrix.M[3][1];
    LocalOrigin4.Z = WorldOrigin4.X * InverseMatrix.M[0][2] + WorldOrigin4.Y * InverseMatrix.M[1][2] + WorldOrigin4.Z * InverseMatrix.M[2][2] + WorldOrigin4.W * InverseMatrix.M[3][2];
    LocalOrigin4.W = WorldOrigin4.X * InverseMatrix.M[0][3] + WorldOrigin4.Y * InverseMatrix.M[1][3] + WorldOrigin4.Z * InverseMatrix.M[2][3] + WorldOrigin4.W * InverseMatrix.M[3][3];
    FVector LocalOrigin = FVector(LocalOrigin4.X, LocalOrigin4.Y, LocalOrigin4.Z);

    // Direction 변환 (Vector - w=0.0으로 평행이동 제외)
    FVector4 WorldDirection4(WorldRayDirection.X, WorldRayDirection.Y, WorldRayDirection.Z, 0.0f);
    FVector4 LocalDirection4;
    LocalDirection4.X = WorldDirection4.X * InverseMatrix.M[0][0] + WorldDirection4.Y * InverseMatrix.M[1][0] + WorldDirection4.Z * InverseMatrix.M[2][0] + WorldDirection4.W * InverseMatrix.M[3][0];
    LocalDirection4.Y = WorldDirection4.X * InverseMatrix.M[0][1] + WorldDirection4.Y * InverseMatrix.M[1][1] + WorldDirection4.Z * InverseMatrix.M[2][1] + WorldDirection4.W * InverseMatrix.M[3][1];
    LocalDirection4.Z = WorldDirection4.X * InverseMatrix.M[0][2] + WorldDirection4.Y * InverseMatrix.M[1][2] + WorldDirection4.Z * InverseMatrix.M[2][2] + WorldDirection4.W * InverseMatrix.M[3][2];
    FVector LocalDirection = FVector(LocalDirection4.X, LocalDirection4.Y, LocalDirection4.Z);
    LocalDirection = LocalDirection.GetNormalized();

    // 로컬 좌표에서 교차 검사
    return Intersect(LocalOrigin, LocalDirection, OutDistance);
}

bool FMeshBVH::IntersectNode(int NodeIndex, const FVector& RayOrigin, const FVector& RayDirection, float& InOutDistance) const
{
    const FMeshBVHNode& Node = Nodes[NodeIndex];

    // AABB 교차 검사
    float tNear;
    if (!Node.BoundingBox.RayIntersects(RayOrigin, RayDirection, tNear))
        return false;

    if (tNear >= InOutDistance)
        return false;

    if (Node.IsLeaf())
    {
        // 삼각형과 교차 검사
        bool bHit = false;
        float Closest = InOutDistance;

        for (int i = 0; i < Node.TriangleCount; ++i)
        {
            int TriIndex = TriangleIndices[Node.FirstTriangle + i];
            const FTriangleBounds& Triangle = Triangles[TriIndex];

            // 간단한 삼각형-레이 교차 (Möller-Trumbore 알고리즘)
            float t;
            if (IntersectRayTriangle(RayOrigin, RayDirection, Triangle.V0, Triangle.V1, Triangle.V2, t))
            {
                if (t < Closest)
                {
                    Closest = t;
                    bHit = true;
                }
            }
        }

        if (bHit)
        {
            InOutDistance = Closest;
        }

        return bHit;
    }

    // 자식 노드 순회
    bool bHit = false;
    if (Node.LeftChild >= 0)
    {
        if (IntersectNode(Node.LeftChild, RayOrigin, RayDirection, InOutDistance))
            bHit = true;
    }
    if (Node.RightChild >= 0)
    {
        if (IntersectNode(Node.RightChild, RayOrigin, RayDirection, InOutDistance))
            bHit = true;
    }

    return bHit;
}

// Möller-Trumbore 레이-삼각형 교차 알고리즘
bool FMeshBVH::IntersectRayTriangle(const FVector& RayOrigin, const FVector& RayDirection,
                                   const FVector& V0, const FVector& V1, const FVector& V2, float& OutT) const
{
    const float EPSILON = 1e-6f;

    FVector edge1 = V1 - V0;
    FVector edge2 = V2 - V0;
    FVector h = FVector::Cross(RayDirection, edge2);
    float a = FVector::Dot(edge1, h);

    if (a > -EPSILON && a < EPSILON)
        return false; // 평행

    float f = 1.0f / a;
    FVector s = RayOrigin - V0;
    float u = f * FVector::Dot(s, h);

    if (u < 0.0f || u > 1.0f)
        return false;

    FVector q = FVector::Cross(s, edge1);
    float v = f * FVector::Dot(RayDirection, q);

    if (v < 0.0f || u + v > 1.0f)
        return false;

    float t = f * FVector::Dot(edge2, q);

    if (t > EPSILON)
    {
        OutT = t;
        return true;
    }

    return false;
}

// ==============================
// FBVH Implementation (TLAS)
// ==============================


FBVH::FBVH() : MaxDepth(0)
{
}

FBVH::~FBVH()
{
    Clear();
}

void FBVH::Build(const TArray<AActor*>& Actors)
{
    TStatId BVHBuildStatId;
    FScopeCycleCounter BVHBuildTimer(BVHBuildStatId);

    Clear();

    if (Actors.Num() == 0)
        return;

    // 1. 액터들의 AABB 정보 수집
    ActorBounds.Reserve(Actors.Num());
    ActorIndices.Reserve(Actors.Num());

    for (int i = 0; i < Actors.Num(); ++i)
    {
        AActor* Actor = Actors[i];
        if (!Actor || Actor->GetActorHiddenInGame())
            continue;

        const FBound* ActorBounds_Local = nullptr;
        bool bHasBounds = false;

        if (const AStaticMeshActor* StaticMeshActor = Cast<const AStaticMeshActor>(Actor))
        {
            for (auto Component : StaticMeshActor->GetComponents()) // 최적화: AABB 컴포넌트만 검색
            {
                if (UAABoundingBoxComponent* AABBComponent = Cast<UAABoundingBoxComponent>(Component))
                {
                    ActorBounds_Local = AABBComponent->GetFBound();
                    bHasBounds = true;
                    break;
                }
            }
        }

        if (bHasBounds)
        {
            // 🚀 StaticMeshActor인 경우 BLAS 자동 생성
            FMeshBVH* MeshBVH = CreateMeshBVH(Actor);

            FActorBounds AB(Actor, *ActorBounds_Local, MeshBVH);
            ActorBounds.Add(AB);
            ActorIndices.Add(ActorBounds.Num() - 1);
        }
    }

    if (ActorBounds.Num() == 0)
        return;

    // 2. 노드 배열 예약 (최악의 경우 2*N-1개 노드)
    Nodes.Reserve(ActorBounds.Num() * 2);

    // 3. 재귀적으로 BVH 구축
    MaxDepth = 0;
    int RootIndex = BuildRecursive(0, ActorBounds.Num(), 0);

    uint64_t BuildCycles = BVHBuildTimer.Finish();
    double BuildTimeMs = FPlatformTime::ToMilliseconds(BuildCycles);

    char buf[256];
    sprintf_s(buf, "[BVH] Built for %d actors, %d nodes, depth %d (Time: %.3fms)\n",
        ActorBounds.Num(), Nodes.Num(), MaxDepth, BuildTimeMs);
    UE_LOG(buf);
}

void FBVH::Clear()
{
    // 🚀 생성된 BLAS들 정리
    for (const auto& ActorBound : ActorBounds)
    {
        if (ActorBound.MeshBVH)
        {
            delete ActorBound.MeshBVH;
        }
    }

    Nodes.Empty();
    ActorBounds.Empty();
    ActorIndices.Empty();
    MaxDepth = 0;
}

AActor* FBVH::Intersect(const FVector& RayOrigin, const FVector& RayDirection, float& OutDistance) const
{
    if (Nodes.Num() == 0)
        return nullptr;

    TStatId BVHIntersectStatId;
    FScopeCycleCounter BVHIntersectTimer(BVHIntersectStatId);

    OutDistance = FLT_MAX;
    AActor* HitActor = nullptr;

    // 최적화된 Ray 생성 (InverseDirection과 Sign 미리 계산)
    FOptimizedRay OptRay(RayOrigin, RayDirection);
    bool bHit = IntersectNode(0, OptRay, OutDistance, HitActor);

    uint64_t IntersectCycles = BVHIntersectTimer.Finish();
    double IntersectTimeMs = FPlatformTime::ToMilliseconds(IntersectCycles);

    if (bHit)
    {
        char buf[256];
        sprintf_s(buf, "[BVH Pick] Hit actor at distance %.3f (Time: %.3fms)\n",
            OutDistance, IntersectTimeMs);
        UE_LOG(buf);
        return HitActor;
    }
    else
    {
        char buf[256];
        sprintf_s(buf, "[BVH Pick] No hit (Time: %.3fms)\n", IntersectTimeMs);
        UE_LOG(buf);
        return nullptr;
    }
}

int FBVH::BuildRecursive(int FirstActor, int ActorCount, int Depth)
{
    MaxDepth = FMath::Max(MaxDepth, Depth);

    int NodeIndex = Nodes.Num();
    FBVHNode NewNode;
    Nodes.Add(NewNode);
    FBVHNode& Node = Nodes[NodeIndex];

    Node.BoundingBox = CalculateBounds(FirstActor, ActorCount);

    if (ActorCount <= MaxActorsPerLeaf || Depth >= MaxBVHDepth)
    {
        Node.FirstActor = FirstActor;
        Node.ActorCount = ActorCount;
        return NodeIndex;
    }

    int BestAxis;
    float BestSplitPos;
    int SplitIndex = FindBestSplit(FirstActor, ActorCount, BestAxis, BestSplitPos);

    if (SplitIndex == FirstActor || SplitIndex == FirstActor + ActorCount)
    {
        Node.FirstActor = FirstActor;
        Node.ActorCount = ActorCount;
        return NodeIndex;
    }

    int ActualSplit = PartitionActors(FirstActor, ActorCount, BestAxis, BestSplitPos);

    int LeftCount = ActualSplit - FirstActor;
    int RightCount = ActorCount - LeftCount;

    if (LeftCount == 0 || RightCount == 0)
    {
        Node.FirstActor = FirstActor;
        Node.ActorCount = ActorCount;
        return NodeIndex;
    }

    Node.LeftChild = BuildRecursive(FirstActor, LeftCount, Depth + 1);
    Node.RightChild = BuildRecursive(ActualSplit, RightCount, Depth + 1);

    return NodeIndex;
}
// BVH.cpp
float FBVH::SurfaceArea(const FBound& b) {
    FVector s = b.Max - b.Min;
    if (s.X <= 0 || s.Y <= 0 || s.Z <= 0) return 0.0f;
    return 2.0f * (s.X * s.Y + s.Y * s.Z + s.Z * s.X);
}

FBound FBVH::CalculateBounds(int FirstActor, int ActorCount) const
{
    FBound Bounds;
    bool bFirst = true;

    for (int i = 0; i < ActorCount; ++i)
    {
        int ActorIndex = ActorIndices[FirstActor + i];
        const FBound& ActorBound = ActorBounds[ActorIndex].Bounds;

        if (bFirst)
        {
            Bounds = ActorBound;
            bFirst = false;
        }
        else
        {
            Bounds.Min.X = FMath::Min(Bounds.Min.X, ActorBound.Min.X);
            Bounds.Min.Y = FMath::Min(Bounds.Min.Y, ActorBound.Min.Y);
            Bounds.Min.Z = FMath::Min(Bounds.Min.Z, ActorBound.Min.Z);

            Bounds.Max.X = FMath::Max(Bounds.Max.X, ActorBound.Max.X);
            Bounds.Max.Y = FMath::Max(Bounds.Max.Y, ActorBound.Max.Y);
            Bounds.Max.Z = FMath::Max(Bounds.Max.Z, ActorBound.Max.Z);
        }
    }

    return Bounds;
}

FBound FBVH::CalculateCentroidBounds(int FirstActor, int ActorCount) const
{
    FBound Bounds;
    bool bFirst = true;

    for (int i = 0; i < ActorCount; ++i)
    {
        int ActorIndex = ActorIndices[FirstActor + i];
        const FVector& Center = ActorBounds[ActorIndex].Center;

        if (bFirst)
        {
            Bounds.Min = Bounds.Max = Center;
            bFirst = false;
        }
        else
        {
            Bounds.Min.X = FMath::Min(Bounds.Min.X, Center.X);
            Bounds.Min.Y = FMath::Min(Bounds.Min.Y, Center.Y);
            Bounds.Min.Z = FMath::Min(Bounds.Min.Z, Center.Z);

            Bounds.Max.X = FMath::Max(Bounds.Max.X, Center.X);
            Bounds.Max.Y = FMath::Max(Bounds.Max.Y, Center.Y);
            Bounds.Max.Z = FMath::Max(Bounds.Max.Z, Center.Z);
        }
    }

    return Bounds;
}

// 🔥 새로 추가: Bound 합치는 유틸리티
static inline FBound Union(const FBound& A, const FBound& B)
{
    FBound Out;
    Out.Min.X = FMath::Min(A.Min.X, B.Min.X);
    Out.Min.Y = FMath::Min(A.Min.Y, B.Min.Y);
    Out.Min.Z = FMath::Min(A.Min.Z, B.Min.Z);

    Out.Max.X = FMath::Max(A.Max.X, B.Max.X);
    Out.Max.Y = FMath::Max(A.Max.Y, B.Max.Y);
    Out.Max.Z = FMath::Max(A.Max.Z, B.Max.Z);
    return Out;
}

int FBVH::FindBestSplit(int FirstActor, int ActorCount, int& OutAxis, float& OutSplitPos)
{
    FBound CentroidBounds = CalculateCentroidBounds(FirstActor, ActorCount);
    FBound ParentBounds = CalculateBounds(FirstActor, ActorCount);

    FVector Extent = CentroidBounds.Max - CentroidBounds.Min;
    OutAxis = 0;
    if (Extent.Y > Extent.X) OutAxis = 1;
    if (Extent.Z > Extent[OutAxis]) OutAxis = 2;

    if (Extent[OutAxis] < KINDA_SMALL_NUMBER)
    {
        OutSplitPos = CentroidBounds.Min[OutAxis];
        return FirstActor + ActorCount / 2;
    }

    // 1) 정렬 - TArray의 Sort 사용
    // 임시 배열 생성 후 정렬
    TArray<int> TempIndices;
    TempIndices.Reserve(ActorCount);
    for (int i = 0; i < ActorCount; ++i)
    {
        TempIndices.Add(ActorIndices[FirstActor + i]);
    }

    TempIndices.Sort([&](int A, int B)
    {
        return ActorBounds[A].Center[OutAxis] < ActorBounds[B].Center[OutAxis];
    });

    // 정렬된 결과를 다시 복사
    for (int i = 0; i < ActorCount; ++i)
    {
        ActorIndices[FirstActor + i] = TempIndices[i];
    }
    // 2) Prefix/Suffix AABB 계산
    TArray<FBound> Prefix;
    TArray<FBound> Suffix;
    Prefix.SetNum(ActorCount);
    Suffix.SetNum(ActorCount);

    Prefix[0] = ActorBounds[ActorIndices[FirstActor]].Bounds;
    for (int i = 1; i < ActorCount; i++)
        Prefix[i] = Union(Prefix[i - 1], ActorBounds[ActorIndices[FirstActor + i]].Bounds);

    Suffix[ActorCount - 1] = ActorBounds[ActorIndices[FirstActor + ActorCount - 1]].Bounds;
    for (int i = ActorCount - 2; i >= 0; i--)
        Suffix[i] = Union(Suffix[i + 1], ActorBounds[ActorIndices[FirstActor + i]].Bounds);

    // 3) SAH 비용 평가
    float BestCost = FLT_MAX;
    int BestSplit = FirstActor + ActorCount / 2;
    float SA_P = SurfaceArea(ParentBounds) + 1e-6f;

    for (int i = 0; i < ActorCount - 1; i++)
    {
        int LeftCount = i + 1;
        int RightCount = ActorCount - LeftCount;

        float SA_L = SurfaceArea(Prefix[i]);
        float SA_R = SurfaceArea(Suffix[i + 1]);

        float Cost = 1.0f + (SA_L / SA_P) * LeftCount + (SA_R / SA_P) * RightCount;

        if (Cost < BestCost)
        {
            BestCost = Cost;
            BestSplit = FirstActor + LeftCount;
            OutSplitPos = ActorBounds[ActorIndices[BestSplit]].Center[OutAxis];
        }
    }

    return BestSplit;
}

//static inline float SurfaceArea(const FBound& b) {
//    FVector s = b.Max - b.Min;
//    if (s.X <= 0 || s.Y <= 0 || s.Z <= 0) return 0.0f;
//    return 2.0f * (s.X * s.Y + s.Y * s.Z + s.Z * s.X);
//}

float FBVH::CalculateSAH(int FirstActor, int LeftCount, int RightCount, const FBound& Parent) const
{
    FBound LB = CalculateBounds(FirstActor, LeftCount);
    FBound RB = CalculateBounds(FirstActor + LeftCount, RightCount);

    float SA_P = SurfaceArea(Parent) + 1e-6f;
    float SA_L = SurfaceArea(LB);
    float SA_R = SurfaceArea(RB);

    constexpr float Ct = 1.0f;
    constexpr float Ci = 1.0f;
    return Ct + Ci * ((SA_L / SA_P) * LeftCount + (SA_R / SA_P) * RightCount);
}

int FBVH::PartitionActors(int FirstActor, int ActorCount, int Axis, float SplitPos)
{
    int Left = FirstActor;
    int Right = FirstActor + ActorCount - 1;

    while (Left <= Right)
    {
        while (Left <= Right)
        {
            int LeftActorIndex = ActorIndices[Left];
            const FVector& LeftCenter = ActorBounds[LeftActorIndex].Center;
            if (LeftCenter[Axis] >= SplitPos)
                break;
            Left++;
        }

        while (Left <= Right)
        {
            int RightActorIndex = ActorIndices[Right];
            const FVector& RightCenter = ActorBounds[RightActorIndex].Center;
            if (RightCenter[Axis] < SplitPos)
                break;
            Right--;
        }

        if (Left < Right)
        {
            int Temp = ActorIndices[Left];
            ActorIndices[Left] = ActorIndices[Right];
            ActorIndices[Right] = Temp;
            Left++;
            Right--;
        }
    }

    return Left;
}

bool FBVH::IntersectNode(int NodeIndex,
    const FOptimizedRay& Ray,
    float& InOutDistance,
    AActor*& OutActor) const
{
    const FBVHNode& Node = Nodes[NodeIndex];

    // 최적화된 Ray-AABB 교차 검사 사용
    float tNear;
    if (!Ray.IntersectAABB(Node.BoundingBox, tNear))
        return false;

    if (tNear >= InOutDistance)
        return false;

    if (Node.IsLeaf())
    {
        bool bHit = false;
        float Closest = InOutDistance;
        AActor* ClosestActor = nullptr;

        for (int i = 0; i < Node.ActorCount; ++i)
        {
            int ActorIndex = ActorIndices[Node.FirstActor + i];
            const FActorBounds& ActorBound = ActorBounds[ActorIndex];
            AActor* Actor = ActorBound.Actor;

            // 🚀 1단계: BoundingSphere 빠른 선검사
            float SphereDistance;
            if (!ActorBound.Sphere.IntersectRay(Ray.Origin, Ray.Direction, SphereDistance))
            {
                // Sphere와 교차하지 않으면 정확한 검사 스킵
                continue;
            }

            // 이미 더 가까운 히트가 있으면 스킵
            if (SphereDistance >= Closest)
            {
                continue;
            }

            // 🚀 2단계: 정확한 교차 검사
            float Dist;
            bool bActorHit = false;

            // BLAS(Per-mesh BVH)가 있으면 사용, 없으면 기존 방식
            if (ActorBound.MeshBVH != nullptr)
            {
                // 🚀 메모리 최적화된 BLAS 사용 (Ray 로컬 변환)
                bActorHit = ActorBound.MeshBVH->IntersectWorldRay(Ray.Origin, Ray.Direction, ActorBound.MeshBVH->WorldMatrix, Dist);
            }
            else
            {
                // 기존 방식: 전체 Actor 교차 검사
                bActorHit = IntersectActor(Actor, Ray.Origin, Ray.Direction, Dist);
            }

            if (bActorHit && Dist < Closest)
            {
                Closest = Dist;
                ClosestActor = Actor;
                bHit = true;
            }
        }

        if (bHit)
        {
            InOutDistance = Closest;
            OutActor = ClosestActor;
        }

        return bHit;
    }

    struct ChildHit
    {
        int Index;
        float tNear;
        bool bValid;
    };

    auto TestChild = [&](int ChildIdx) -> ChildHit
        {
            if (ChildIdx < 0) return { ChildIdx, FLT_MAX, false };
            float tN;
            if (Ray.IntersectAABB(Nodes[ChildIdx].BoundingBox, tN))
                return { ChildIdx, tN, true };
            return { ChildIdx, FLT_MAX, false };
        };

    ChildHit L = TestChild(Node.LeftChild);
    ChildHit R = TestChild(Node.RightChild);

    bool bHit = false;

    if (L.bValid && R.bValid)
    {
        const ChildHit First = (L.tNear < R.tNear) ? L : R;
        const ChildHit Second = (L.tNear < R.tNear) ? R : L;

        if (IntersectNode(First.Index, Ray, InOutDistance, OutActor))
            bHit = true;

        if (InOutDistance > Second.tNear)
        {
            if (IntersectNode(Second.Index, Ray, InOutDistance, OutActor))
                bHit = true;
        }
    }
    else if (L.bValid)
    {
        if (IntersectNode(L.Index, Ray, InOutDistance, OutActor))
            bHit = true;
    }
    else if (R.bValid)
    {
        if (IntersectNode(R.Index, Ray, InOutDistance, OutActor))
            bHit = true;
    }

    return bHit;
}

bool FBVH::IntersectActor(const AActor* Actor, const FVector& RayOrigin, const FVector& RayDirection,
    float& OutDistance) const
{
    FRay Ray;
    Ray.Origin = RayOrigin;
    Ray.Direction = RayDirection;

    return CPickingSystem::CheckActorPicking(Actor, Ray, OutDistance);
}

// 🚀 StaticMeshActor로부터 BLAS(FMeshBVH) 생성
FMeshBVH* FBVH::CreateMeshBVH(const AActor* Actor)
{
    const AStaticMeshActor* StaticMeshActor = Cast<const AStaticMeshActor>(Actor);
    if (!StaticMeshActor) return nullptr;

    // StaticMeshComponent 찾기
    UStaticMeshComponent* StaticMeshComponent = nullptr;
    for (auto Component : StaticMeshActor->GetComponents())
    {
        if (UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Component))
        {
            StaticMeshComponent = SMC;
            break;
        }
    }

    if (!StaticMeshComponent) return nullptr;

    // 메시 데이터 로드
    FStaticMesh* StaticMesh = StaticMeshComponent->GetStaticMesh()->GetStaticMeshAsset(); 


    if (!StaticMesh || StaticMesh->Vertices.Num() == 0) return nullptr;

    // 🚀 메모리 최적화: 로컬 좌표만 사용, 변환 행렬 저장
    FMatrix WorldMatrix = StaticMeshComponent->GetWorldMatrix();

    // 로컬 좌표 정점 배열 생성 (변환 없음!)
    TArray<FVector> LocalVertices;
    TArray<int> Indices;

    // 인덱스가 있는 경우
    if (StaticMesh->Indices.Num() >= 3)
    {
        for (const auto& Vertex : StaticMesh->Vertices)
        {
            LocalVertices.Add(FVector(Vertex.pos.X, Vertex.pos.Y, Vertex.pos.Z));
        }
        // 인덱스 데이터 복사 (타입 변환)
        Indices.Reserve(StaticMesh->Indices.Num());
        for (int i = 0; i < StaticMesh->Indices.Num(); ++i)
        {
            Indices.Add(StaticMesh->Indices[i]);
        }
    }
    // 인덱스가 없는 경우: 순차적 삼각형
    else if (StaticMesh->Vertices.Num() >= 3)
    {
        for (int i = 0; i < StaticMesh->Vertices.Num(); ++i)
        {
            const auto& Vertex = StaticMesh->Vertices[i];
            LocalVertices.Add(FVector(Vertex.pos.X, Vertex.pos.Y, Vertex.pos.Z));
            Indices.Add(i);
        }
    }

    if (LocalVertices.Num() == 0 || Indices.Num() < 3) return nullptr;

    // FMeshBVH 생성 및 구축 (로컬 좌표로)
    FMeshBVH* MeshBVH = new FMeshBVH();
    MeshBVH->WorldMatrix = WorldMatrix;
    MeshBVH->InverseWorldMatrix = WorldMatrix.InverseAffine();
    MeshBVH->BuildFromTriangles(LocalVertices, Indices);

  /*  char buf[256];
    sprintf_s(buf, "[BLAS] Created MeshBVH for %s: %d triangles, %d nodes\n",
              Cast<Actor>(StaticMeshActor)->GetName().ToString().c_str(), Indices.Num() / 3, MeshBVH->Nodes.Num());
    UE_LOG(buf);*/

    return MeshBVH;
}
