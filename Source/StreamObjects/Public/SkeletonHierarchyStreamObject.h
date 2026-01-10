// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "ModelStreamObject.h"
#include "Transport/MobuUdpTransport.h"


struct FLiveLinkSkeletonStaticData;
struct FLiveLinkAnimationFrameData;

// FBModelSkeleton and FBModelRoot wrapper
class FSkeletonHierarchyStreamObject : public FModelStreamObject
{
private:
	const TArray<FString> SkeletonStreamOptions = { TEXT("Root Only"), TEXT("Full Hierarchy"), TEXT("Skeleton Hierarchy") };

	enum FSkeletonStreamMode
	{
		RootOnly,
		FullHierarchy,
		SkeletonHierarchy
	};

public:
	FSkeletonHierarchyStreamObject(const FBModel* ModelPointer);

	virtual const FString GetStreamOptions() const override;

	// Override Refresh to only add Skeletal Children to the stream Hierarchy
	virtual void Refresh(const TSharedPtr<ILiveLinkProvider> Provider) override;
	virtual void UpdateSubjectFrame(const TSharedPtr<ILiveLinkProvider> Provider, FLiveLinkWorldTime WorldTime, FQualifiedFrameTime QualifiedFrameTime) override;

	void UpdateSubjectStaticData(FLiveLinkSkeletonStaticData& InOutAnimationFrame);
	void UpdateSubjectFrameData(FLiveLinkAnimationFrameData& InOutAnimationFrame);

private:
	TArray<FName> BoneNames;
	TArray<int32> BoneParents;
	TArray<const FBModel*> BoneModels;

private:
	FMobuUdpTransport* UdpTransport = nullptr;
	std::string BuildSkeletonStaticJson() const;
	std::string BuildSkeletonFrameJson() const;

public:
	void SetUdpTransport(FMobuUdpTransport* InUdp)
	{
		UdpTransport = InUdp;
	}
	uint32 LastEpochSentStatic = 0;
};