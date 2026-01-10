// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkeletonHierarchyStreamObject.h"
#include "MobuLiveLinkUtilities.h"

#include "Roles/LiveLinkAnimationRole.h"
#include "Roles/LiveLinkAnimationTypes.h"

//新加
#include <sstream>
#include "MobuLiveLinkStreamObjects.h"

static std::string ToUtf8(const FString& S)
{
	return std::string(TCHAR_TO_UTF8(*S));
}




FSkeletonHierarchyStreamObject::FSkeletonHierarchyStreamObject(const FBModel* ModelPointer) :
	FModelStreamObject(ModelPointer)
{
	StreamingMode = FSkeletonStreamMode::SkeletonHierarchy;
};

const FString FSkeletonHierarchyStreamObject::GetStreamOptions() const
{
	return FString::Join(SkeletonStreamOptions, _T("~"));
};

void FSkeletonHierarchyStreamObject::Refresh(const TSharedPtr<ILiveLinkProvider> Provider)
{


	BoneNames.Empty();
	BoneParents.Empty();
	BoneModels.Empty();

	if (StreamingMode == FSkeletonStreamMode::RootOnly)
	{
		FModelStreamObject::Refresh(Provider);
	}
	else
	{
		FLiveLinkStaticDataStruct AnimationData = (FLiveLinkSkeletonStaticData::StaticStruct());
		FModelStreamObject::UpdateBaseStaticData(RootModel, bSendAnimatable, *AnimationData.Cast<FLiveLinkBaseStaticData>());
		UpdateSubjectStaticData(*AnimationData.Cast<FLiveLinkSkeletonStaticData>());
		Provider->UpdateSubjectStaticData(SubjectName, ULiveLinkAnimationRole::StaticClass(), MoveTemp(AnimationData));
	}

	if (FMobuUdpTransport* Udp = StreamObjectManagement::GetUdpTransport())
	{
		//const std::string Subject = ToUtf8(SubjectName.ToString()); // 如果 SubjectName 是 FString 就直接 ToUtf8(SubjectName)
		//const std::string Subject = "MobuSkeleton";

		Udp->SendJson(1, TCHAR_TO_UTF8(*SubjectName.ToString()), BuildSkeletonStaticJson());
		FBTrace("Skeleton Static Sent bones=%d\n", BoneNames.Num());
	}
	FBTrace("Skeleton Refresh CALLED: bones(before)=%d\n", BoneNames.Num());

};

std::string FSkeletonHierarchyStreamObject::BuildSkeletonStaticJson() const
{
	std::ostringstream os;
	os << "{\"bone_names\":[";
	for (int32 i = 0; i < BoneNames.Num(); ++i)
	{
		os << "\"" << ToUtf8(BoneNames[i].ToString()) << "\"";
		if (i + 1 < BoneNames.Num()) os << ",";
	}
	os << "],\"bone_parents\":[";
	for (int32 i = 0; i < BoneParents.Num(); ++i)
	{
		os << BoneParents[i];
		if (i + 1 < BoneParents.Num()) os << ",";
	}
	os << "]}";
	return os.str();
}

std::string FSkeletonHierarchyStreamObject::BuildSkeletonFrameJson() const
{
	std::ostringstream os;
	os << "{\"transforms\":[";

	const int32 NumBones = BoneModels.Num();

	// 1) 先收集每根骨骼的 Global（按 Static 顺序）
	TArray<FTransform> Global;
	Global.SetNum(NumBones);

	for (int32 i = 0; i < NumBones; ++i)
	{
		const FBModel* BoneModel = BoneModels[i];
		if (!BoneModel)
		{
			Global[i] = FTransform::Identity;
			continue;
		}

		// 这里你现有函数大概率是“全局/世界”变换（你现在就是这么用的）
		FTransform Xf = MobuUtilities::UnrealTransformFromModel(const_cast<FBModel*>(BoneModel), true);

		// 强制稳定：去掉 scale、归一化 rotation
		Xf.NormalizeRotation();
		Xf.SetScale3D(FVector::OneVector);

		Global[i] = Xf;
	}

	// 2) 计算 Local = Global relative to ParentGlobal
	TArray<FTransform> Local;
	Local.SetNum(NumBones);

	for (int32 i = 0; i < NumBones; ++i)
	{
		const int32 Parent = BoneParents.IsValidIndex(i) ? BoneParents[i] : -1;

		if (Parent < 0 || !Global.IsValidIndex(Parent))
		{
			Local[i] = Global[i];
		}
		else
		{
			// UE: 子相对父（局部）
			Local[i] = Global[i].GetRelativeTransform(Global[Parent]);
		}

		Local[i].NormalizeRotation();
		Local[i].SetScale3D(FVector::OneVector);
	}

	// 3) 输出 JSON（数量必须严格等于骨骼数）
	for (int32 i = 0; i < NumBones; ++i)
	{
		const FVector T = Local[i].GetTranslation();
		const FQuat   R = Local[i].GetRotation();
		const FVector S = Local[i].GetScale3D(); // 这里始终是 1,1,1

		os << "{\"t\":[" << T.X << "," << T.Y << "," << T.Z << "],"
			"\"r\":[" << R.X << "," << R.Y << "," << R.Z << "," << R.W << "],"
			"\"s\":[" << S.X << "," << S.Y << "," << S.Z << "]}";

		if (i + 1 < NumBones) os << ",";
	}

	os << "]}";
	return os.str();
}

void FSkeletonHierarchyStreamObject::UpdateSubjectFrame(const TSharedPtr<ILiveLinkProvider> Provider, FLiveLinkWorldTime WorldTime, FQualifiedFrameTime QualifiedFrameTime)
{

	if (!bIsActive)
	{
		return;
	}

	if (StreamingMode == FSkeletonStreamMode::RootOnly)
	{
		FModelStreamObject::UpdateSubjectFrame(Provider, WorldTime, QualifiedFrameTime);
	}
	else
	{
		FLiveLinkFrameDataStruct AnimationData(FLiveLinkAnimationFrameData::StaticStruct());
		FModelStreamObject::UpdateBaseFrameData(RootModel, bSendAnimatable, WorldTime, QualifiedFrameTime, *AnimationData.Cast<FLiveLinkAnimationFrameData>());
		UpdateSubjectFrameData(*AnimationData.Cast<FLiveLinkAnimationFrameData>());
		Provider->UpdateSubjectFrameData(SubjectName, MoveTemp(AnimationData));
	}

	if (FMobuUdpTransport* Udp = StreamObjectManagement::GetUdpTransport())
	{
		//const uint32 Epoch = FMobuLiveLink::UeSubscribeEpoch.load();
		const uint32 Epoch = StreamObjectManagement::GetUeSubscribeEpoch();


		// UE 刚 hello 过（epoch变化）就补发一次 Static
		if (Epoch != 0 && Epoch != LastEpochSentStatic)
		{
			Udp->SendJson(1, TCHAR_TO_UTF8(*SubjectName.ToString()), BuildSkeletonStaticJson());
			LastEpochSentStatic = Epoch;
		}

		//const std::string Subject = ToUtf8(SubjectName.ToString());
		//const std::string Subject = "MobuSkeleton";

		//UdpTransport->SendJson(2 /*AnimationFrame*/, Subject, BuildSkeletonFrameJson());
		Udp->SendJson(2, TCHAR_TO_UTF8(*SubjectName.ToString()), BuildSkeletonFrameJson());
	}

};

void FSkeletonHierarchyStreamObject::UpdateSubjectStaticData(FLiveLinkSkeletonStaticData& InOutAnimationFrame)
{
	BoneNames.Emplace(RootModel->Name);
	BoneParents.Emplace(-1);
	BoneModels.Emplace(RootModel);

	TArray<TPair<int, FBModel*>> SearchList;
	TArray<TPair<int, FBModel*>> SearchListNext;

	SearchList.Emplace(0, (FBModel*)RootModel);

	while (SearchList.Num() > 0)
	{
		for (const TPair<int, FBModel*>& SearchPair : SearchList)
		{
			int ParentIdx = SearchPair.Key;
			FBModel* SearchModel = SearchPair.Value;
			int ChildCount = SearchModel->Children.GetCount();
			for (int ChildIdx = 0; ChildIdx < ChildCount; ++ChildIdx)
			{
				FBModel* ChildModel = SearchModel->Children[ChildIdx];

				if (StreamingMode == FSkeletonStreamMode::SkeletonHierarchy)
				{
					// Only want joints when streaming Skeletal Hierarchy
					int ChildModelType = ChildModel->GetTypeId();
					if (!(ChildModelType == FBModelSkeleton::TypeInfo || ChildModelType == FBModelRoot::TypeInfo))
					{
						continue;
					}
				}

				BoneNames.Emplace(ChildModel->Name);
				BoneParents.Emplace(ParentIdx);
				BoneModels.Emplace(ChildModel);

				SearchListNext.Emplace(BoneModels.Num() - 1, ChildModel);
			}
		}
		SearchList = SearchListNext;
		SearchListNext.Reset();
	}

	InOutAnimationFrame.BoneNames = BoneNames;
	InOutAnimationFrame.BoneParents = BoneParents;

	if (bSendAnimatable)
	{
		for (int BoneIndex = 0; BoneIndex < BoneModels.Num(); ++BoneIndex)
		{
			const FBModel* Model = BoneModels[BoneIndex];
			InOutAnimationFrame.PropertyNames.Append(MobuUtilities::GetAllAnimatableCurveNames(const_cast<FBModel*>(BoneModels[BoneIndex]), BoneNames[BoneIndex].ToString()));
		}
	}
}

void FSkeletonHierarchyStreamObject::UpdateSubjectFrameData(FLiveLinkAnimationFrameData& InOutAnimationFrame)
{
	int BoneCount = BoneNames.Num();
	InOutAnimationFrame.Transforms.SetNum(BoneCount);

	TArray<FTransform> ParentInverseTransforms;
	ParentInverseTransforms.SetNum(BoneCount);

	// loop through children here
	for (int BoneIndex = 0; BoneIndex < BoneModels.Num(); ++BoneIndex)
	{
		InOutAnimationFrame.Transforms[BoneIndex] = MobuUtilities::UnrealTransformFromModel(const_cast<FBModel*>(BoneModels[BoneIndex]));

		// We seem to be getting NaNs from somewhere for some reason, so let's trap them here to prevent the engine from hitting the Ensure()
		if (InOutAnimationFrame.Transforms[BoneIndex].ContainsNaN())
		{
			FBTrace("ERROR - Bone %s for Subject %s contains NaNs - %s\n", TCHAR_TO_UTF8(*BoneNames[BoneIndex].ToString()), TCHAR_TO_UTF8(*SubjectName.ToString()), TCHAR_TO_UTF8(*InOutAnimationFrame.Transforms[BoneIndex].ToString()));
			ParentInverseTransforms[BoneIndex].SetIdentity();
			InOutAnimationFrame.Transforms[BoneIndex].SetIdentity();
		}
		else
		{
			ParentInverseTransforms[BoneIndex] = InOutAnimationFrame.Transforms[BoneIndex].Inverse();
			if (BoneParents[BoneIndex] != -1)
			{
				InOutAnimationFrame.Transforms[BoneIndex] = InOutAnimationFrame.Transforms[BoneIndex] * ParentInverseTransforms[BoneParents[BoneIndex]];
			}
		}

		if (bSendAnimatable)
		{
			// Stream all parameters of all bones as "<BoneName>:<ParameterName>"
			InOutAnimationFrame.PropertyValues.Append(MobuUtilities::GetAllAnimatableCurveValues(const_cast<FBModel*>(BoneModels[BoneIndex])));
		}
	}
}
