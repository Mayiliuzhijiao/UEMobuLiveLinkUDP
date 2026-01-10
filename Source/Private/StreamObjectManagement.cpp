// Copyright Epic Games, Inc. All Rights Reserved.

#include "MobuLiveLinkStreamObjects.h"

//#include "ModelStreamObject.h"
//#include "CameraStreamObject.h"
//#include "LightStreamObject.h"
//#include "SkeletonHierarchyStreamObject.h"
//#include "EditorActiveCameraStreamObject.h"


FMobuUdpTransport* StreamObjectManagement::UdpTransport = nullptr;
std::atomic<uint32> StreamObjectManagement::UeSubscribeEpoch{ 0 };


uint32 StreamObjectManagement::GetUeSubscribeEpoch()
{
	return UeSubscribeEpoch.load(std::memory_order_relaxed);
}

void StreamObjectManagement::BumpUeSubscribeEpoch()
{
	UeSubscribeEpoch.fetch_add(1, std::memory_order_relaxed);
}

TSharedPtr<IStreamObject> StreamObjectManagement::FBModelToStreamObject(FBModel* SourceModel)
{

	const int SourceType = SourceModel->GetTypeId();

	if (SourceType == FBCamera::TypeInfo)
	{
		return StoreCamera(SourceModel);
	}
	else if (SourceType == FBLight::TypeInfo)
	{
		return StoreLight(SourceModel);
	}
	else if (SourceType == FBModelSkeleton::TypeInfo || SourceType == FBModelRoot::TypeInfo)
	{
		return StoreSkeleton(SourceModel);
	}
	else
	{
		return StoreGeneric(SourceModel);
	}
};

TSharedPtr<IStreamObject> StreamObjectManagement::StoreCamera(const FBModel* Model)
{
	FBTrace("%s is a Camera!\n", (const char*)Model->LongName);

	TSharedPtr<IStreamObject> CameraStore = MakeShared<FCameraStreamObject>(Model);
	return CameraStore;
}

TSharedPtr<IStreamObject> StreamObjectManagement::StoreLight(const FBModel* Model)
{
	FBTrace("%s is a Light!\n", (const char*)Model->LongName);

	TSharedPtr<IStreamObject> LightStore = MakeShared<FLightStreamObject>(Model);
	return LightStore;
}

TSharedPtr<IStreamObject> StreamObjectManagement::StoreSkeleton(const FBModel* Model)
{
	FBTrace("%s is a Skeleton!\n", (const char*)Model->LongName);

	//TSharedPtr<IStreamObject> SkeletonStore = MakeShared<FSkeletonHierarchyStreamObject>(Model);

	//新增
	TSharedPtr<FSkeletonHierarchyStreamObject> SkeletonStore = MakeShared<FSkeletonHierarchyStreamObject>(Model);

	// 注入 UDP（如果还没 Set，则为 nullptr，不影响原逻辑）
	//SkeletonStore->SetUdpTransport(StreamObjectManagement::UdpTransport);
	//FBTrace("StoreSkeleton: Udp=%p\n", StreamObjectManagement::UdpTransport);
	//FBTrace("StoreSkeleton CALLED: Model=%p Name=%s\n",
	//	Model,
	//	Model ? Model->Name : "<null>");


	return SkeletonStore;
}

TSharedPtr<IStreamObject> StreamObjectManagement::StoreGeneric(const FBModel* Model)
{
	FBTrace("%s is an Unknown Type! - %s\n", (const char*)Model->LongName, ((FBModel*)Model)->ClassName());

	TSharedPtr<IStreamObject> GenericStore = MakeShared<FModelStreamObject>(Model);
	return GenericStore;
}