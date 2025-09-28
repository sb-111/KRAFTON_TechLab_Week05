#pragma once
#include "Vector.h"
#include "UEContainer.h"
#include"AABoundingBoxComponent.h"
#include "Actor.h"

#include <cmath>


struct FBound;
class FMeshBVH;
// 빠른 스크리닝을 위한 BoundingSphere
struct FBoundingSphere
{
    FVector Center;
    float Radius;

    FBoundingSphere() : Center(FVector()), Radius(0.0f) {}
    FBoundingSphere(const FVector& InCenter, float InRadius) : Center(InCenter), Radius(InRadius) {}

    // AABB로부터 BoundingSphere 생성 (최적 크기)
    static FBoundingSphere FromAABB(const FBound& Box)
    {
        FVector center = (Box.Min + Box.Max) * 0.5f;
        FVector extent = (Box.Max - Box.Min) * 0.5f;
        float radius = extent.Size(); // 대각선 거리의 절반
        return FBoundingSphere(center, radius);
    }

    // Ray-Sphere 교차 검사 (매우 빠름)
    inline bool IntersectRay(const FVector& RayOrigin, const FVector& RayDirection, float& OutDistance) const
    {
       const FVector oc = RayOrigin - Center;
        float a = RayDirection.SizeSquared();
        float b = 2.0f * FVector::Dot(oc, RayDirection);
        float c = oc.SizeSquared() - Radius * Radius;

        float discriminant = b * b - 4 * a * c;
        if (discriminant < 0.0f) return false;

        float sqrt_discriminant = sqrtf(discriminant);
        float t1 = (-b - sqrt_discriminant) / (2.0f * a);
        float t2 = (-b + sqrt_discriminant) / (2.0f * a);

        if (t1 > 0.0f) {
            OutDistance = t1;
            return true;
        } else if (t2 > 0.0f) {
            OutDistance = t2;
            return true;
        }
        return false;
    }
};

// 최적화된 Ray-AABB 교차 검사를 위한 구조체
struct alignas(16) FOptimizedRay
{
    FVector Origin;
    FVector Direction;
    FVector InverseDirection;  // 1.0f / Direction (division 제거용)
    int Sign[3];              // Direction의 부호 (branchless용)

    FOptimizedRay(const FVector& InOrigin, const FVector& InDirection)
        : Origin(InOrigin), Direction(InDirection)
    {
        // InverseDirection 계산 (0으로 나누기 방지)
        InverseDirection.X = (std::abs(InDirection.X) < KINDA_SMALL_NUMBER) ?
                            (InDirection.X < 0.0f ? -1e30f : 1e30f) : 1.0f / InDirection.X;
        InverseDirection.Y = (std::abs(InDirection.Y) < KINDA_SMALL_NUMBER) ?
                            (InDirection.Y < 0.0f ? -1e30f : 1e30f) : 1.0f / InDirection.Y;
        InverseDirection.Z = (std::abs(InDirection.Z) < KINDA_SMALL_NUMBER) ?
                            (InDirection.Z < 0.0f ? -1e30f : 1e30f) : 1.0f / InDirection.Z;

        // Sign 계산 (branchless slab method용)
        Sign[0] = (InverseDirection.X < 0.0f) ? 1 : 0;
        Sign[1] = (InverseDirection.Y < 0.0f) ? 1 : 0;
        Sign[2] = (InverseDirection.Z < 0.0f) ? 1 : 0;
    }

    // 최적화된 Ray-AABB 교차 검사 (branchless slab method)
    inline bool IntersectAABB(const FBound& Box, float& OutTNear) const
    {
        // AABB의 min/max를 배열로 접근하기 위한 설정
        FVector BoundsArray[2] = { Box.Min, Box.Max };

        float tmin = (BoundsArray[Sign[0]].X - Origin.X) * InverseDirection.X;
        float tmax = (BoundsArray[1 - Sign[0]].X - Origin.X) * InverseDirection.X;

        float tymin = (BoundsArray[Sign[1]].Y - Origin.Y) * InverseDirection.Y;
        float tymax = (BoundsArray[1 - Sign[1]].Y - Origin.Y) * InverseDirection.Y;

        // Branch 없이 min/max 계산
        tmin = FMath::Max(tmin, tymin);
        tmax = FMath::Min(tmax, tymax);

        float tzmin = (BoundsArray[Sign[2]].Z - Origin.Z) * InverseDirection.Z;
        float tzmax = (BoundsArray[1 - Sign[2]].Z - Origin.Z) * InverseDirection.Z;

        tmin = FMath::Max(tmin, tzmin);
        tmax = FMath::Min(tmax, tzmax);

        // 교차 여부 및 거리 반환
        OutTNear = tmin;
        return (tmax >= tmin) && (tmax >= 0.0f);
    }
};

// BVH 노드 구조체
struct FBVHNode
{
    FBound BoundingBox;

    // 리프 노드용 데이터
    int FirstActor;  // 리프인 경우: 첫 번째 액터 인덱스, 내부 노드인 경우: -1
    int ActorCount;  // 리프인 경우: 액터 개수, 내부 노드인 경우: -1

    // 내부 노드용 데이터
    int LeftChild;   // 왼쪽 자식 노드 인덱스
    int RightChild;  // 오른쪽 자식 노드 인덱스

    // 생성자
    FBVHNode()
        : FirstActor(-1), ActorCount(-1), LeftChild(-1), RightChild(-1)
    {
    }

    // 리프 노드인지 확인
    bool IsLeaf() const { return FirstActor >= 0 && ActorCount > 0; }
};

// 액터의 AABB와 포인터를 저장
struct FActorBounds
{
    FBound Bounds;
    FBoundingSphere Sphere;    // 🚀 빠른 스크리닝용 추가
    AActor* Actor;
    FVector Center;
    FMeshBVH* MeshBVH;         // 🚀 BLAS: Per-mesh BVH 포인터 (StaticMeshActor용)

    FActorBounds() : Actor(nullptr), MeshBVH(nullptr) {}
    FActorBounds(AActor* InActor, const FBound& InBounds, FMeshBVH* InMeshBVH = nullptr)
        : Actor(InActor), Bounds(InBounds), MeshBVH(InMeshBVH)
    {
        Center = (InBounds.Min + InBounds.Max) * 0.5f;
        Sphere = FBoundingSphere::FromAABB(InBounds);  // 🚀 Sphere 미리 계산
    }
};

// Per-Mesh BVH (BLAS - Bottom Level Acceleration Structure)
// StaticMeshActor의 삼각형들을 위한 내부 BVH
class FMeshBVH
{
public:
    struct FTriangleBounds
    {
        FVector V0, V1, V2;  // 삼각형 꼭짓점
        FBound Bounds;       // 삼각형 AABB
        FBoundingSphere Sphere; // 삼각형 Sphere

        FTriangleBounds() {}
        FTriangleBounds(const FVector& InV0, const FVector& InV1, const FVector& InV2)
            : V0(InV0), V1(InV1), V2(InV2)
        {
            // 삼각형 AABB 계산
            Bounds.Min = FVector(
                FMath::Min(FMath::Min(V0.X, V1.X), V2.X),
                FMath::Min(FMath::Min(V0.Y, V1.Y), V2.Y),
                FMath::Min(FMath::Min(V0.Z, V1.Z), V2.Z)
            );
            Bounds.Max = FVector(
                FMath::Max(FMath::Max(V0.X, V1.X), V2.X),
                FMath::Max(FMath::Max(V0.Y, V1.Y), V2.Y),
                FMath::Max(FMath::Max(V0.Z, V1.Z), V2.Z)
            );

            // 삼각형 Sphere 계산
            Sphere = FBoundingSphere::FromAABB(Bounds);
        }
    };

    struct FMeshBVHNode
    {
        FBound BoundingBox;
        int FirstTriangle;  // 리프: 첫 번째 삼각형 인덱스
        int TriangleCount;  // 리프: 삼각형 개수
        int LeftChild;      // 내부: 왼쪽 자식
        int RightChild;     // 내부: 오른쪽 자식

        FMeshBVHNode() : FirstTriangle(-1), TriangleCount(-1), LeftChild(-1), RightChild(-1) {}
        bool IsLeaf() const { return FirstTriangle >= 0 && TriangleCount > 0; }
    };

    TArray<FMeshBVHNode> Nodes;
    TArray<FTriangleBounds> Triangles;
    TArray<int> TriangleIndices;
    FMatrix WorldMatrix;      // 🚀 월드 변환 행렬 저장
    FMatrix InverseWorldMatrix; // 🚀 역변환 행렬 (Ray → 로컬)

    // 삼각형 배열로부터 BVH 구축
    void BuildFromTriangles(const TArray<FVector>& Vertices, const TArray<int>& Indices);

    // Ray와 교차 검사 (로컬 좌표 기반)
    bool Intersect(const FVector& RayOrigin, const FVector& RayDirection, float& OutDistance) const;

    // 월드 Ray와 교차 검사 (변환 행렬 사용)
    bool IntersectWorldRay(const FVector& WorldRayOrigin, const FVector& WorldRayDirection,
                          const FMatrix& WorldMatrix, float& OutDistance) const;

private:
    int BuildRecursive(int FirstTriangle, int TriangleCount);
    bool IntersectNode(int NodeIndex, const FVector& RayOrigin, const FVector& RayDirection, float& InOutDistance) const;
    bool IntersectRayTriangle(const FVector& RayOrigin, const FVector& RayDirection,
                              const FVector& V0, const FVector& V1, const FVector& V2, float& OutT) const;

    static const int MaxTrianglesPerLeaf = 4;  // 리프당 최대 삼각형 수
};

// 고성능 BVH 구현 (TLAS - Top Level Acceleration Structure)
class FBVH
{
public:
    FBVH();
    ~FBVH();

    // 액터 배열로부터 BVH 구축
    void Build(const TArray<AActor*>& Actors);
    void Clear();

    // 빠른 레이 교차 검사 - 가장 가까운 액터 반환
    AActor* Intersect(const FVector& RayOrigin, const FVector& RayDirection, float& OutDistance) const;

    // 통계 정보
    int GetNodeCount() const { return Nodes.Num(); }
    int GetActorCount() const { return ActorBounds.Num(); }
    int GetMaxDepth() const { return MaxDepth; }

    // 렌더링을 위한 노드 접근
    const TArray<FBVHNode>& GetNodes() const { return Nodes; }

    static float SurfaceArea(const FBound& b);
private:
    TArray<FBVHNode> Nodes;
    TArray<FActorBounds> ActorBounds;
    TArray<int> ActorIndices; // 정렬된 액터 인덱스

    int MaxDepth;

    // 재귀 구축 함수
    int BuildRecursive(int FirstActor, int ActorCount, int Depth = 0);

    // 경계 박스 계산
    FBound CalculateBounds(int FirstActor, int ActorCount) const;
    FBound CalculateCentroidBounds(int FirstActor, int ActorCount) const;

    // Surface Area Heuristic을 이용한 최적 분할
    int FindBestSplit(int FirstActor, int ActorCount, int& OutAxis, float& OutSplitPos);
    float CalculateSAH(int FirstActor, int LeftCount, int RightCount, const FBound& ParentBounds) const;

    // 액터 분할
    int PartitionActors(int FirstActor, int ActorCount, int Axis, float SplitPos);

    bool IntersectNode(int NodeIndex, const FOptimizedRay& Ray, float& InOutDistance, AActor*& OutActor) const;

    //// 재귀 교차 검사 (깊이 제한 추가)
    //bool IntersectNode(int NodeIndex, const FVector& RayOrigin, const FVector& RayDirection,
    //                   float& InOutDistance, AActor*& OutActor, int RecursionDepth = 0) const;

    // 액터와의 교차 검사
    bool IntersectActor(const AActor* Actor, const FVector& RayOrigin, const FVector& RayDirection,
                        float& OutDistance) const;

    // BLAS 생성 헬퍼 함수
    static FMeshBVH* CreateMeshBVH(const AActor* Actor);

    // 상수
    static const int MaxActorsPerLeaf = 8;  // 리프당 최대 액터 수 (마이크로 BVH용)
    static const int MaxBVHDepth = 24;      // 최대 깊이
    static const int SAHSamples = 10;       // SAH 샘플링 수
};