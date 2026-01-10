// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

//--- Include all Stream Objects here

#include "ModelStreamObject.h"
#include "CameraStreamObject.h"
#include "LightStreamObject.h"
#include "SkeletonHierarchyStreamObject.h"
#include "EditorActiveCameraStreamObject.h"

#include "Transport/MobuUdpTransport.h"
#include <atomic>

//class FBModel;
//class IStreamObject;
// Static Class providing easy creation of Stream Objects
class StreamObjectManagement
{
public:
	static TSharedPtr<IStreamObject> FBModelToStreamObject(FBModel* SourceModel);

	static TSharedPtr<IStreamObject> StoreCamera(const FBModel* CameraModel);
	static TSharedPtr<IStreamObject> StoreLight(const FBModel* LightModel);
	static TSharedPtr<IStreamObject> StoreGeneric(const FBModel* Model);
	static TSharedPtr<IStreamObject> StoreSkeleton(const FBModel* SkeletonModel);

public:
	// ✅ 全局设置一次
	static void SetUdpTransport(FMobuUdpTransport* InUdp) { UdpTransport = InUdp; }
	static FMobuUdpTransport* GetUdpTransport() { return UdpTransport; }
private:

	// ✅ 必须是 static，否则 static 函数用不了
	static FMobuUdpTransport* UdpTransport;

public:
	static uint32 GetUeSubscribeEpoch();
	static void BumpUeSubscribeEpoch();

private:
	static std::atomic<uint32> UeSubscribeEpoch;

};