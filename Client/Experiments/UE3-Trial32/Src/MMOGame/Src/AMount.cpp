#include "..\stdafx.h"
#include "..\MMOFacade.h"
#include "net/message_handler.h"
#include "attribute_def.h"
#include "EnginePrivate.h"
#include "MMOGameClasses.h"
#include "MMOGameUIClasses.h"

IMPLEMENT_CLASS(UMount)


//void UMount::InitMount(class UAvatarData* Mount)
//{
//}
//void UMount::AttachActor(class AMMOActor* InActor)
//{
//
//}

void UMount::RefreshMountAnimSet(class UAvatarData* MountAvatar)
{
	if(MountAvatar != NULL)
	{

		for(INT i = 0; i < MountAvatar->WeaponAnimSetPairs.Num(); ++i)
		{
			if(EWT_Weapon_0 == MountAvatar->WeaponAnimSetPairs(i).WeaponType)
			{
				if(SkelMeshComponent != NULL && MountAvatar->WeaponAnimSetPairs(i).AnimSets.Num() > 0)
				{
					SkelMeshComponent->AnimSets.Remove(0, SkelMeshComponent->AnimSets.Num());
					for(INT j = 0; j < MountAvatar->WeaponAnimSetPairs(i).AnimSets.Num(); ++j)
					{	
						SkelMeshComponent->AnimSets.AddItem(MountAvatar->WeaponAnimSetPairs(i).AnimSets(j));
					}
					SkelMeshComponent->UpdateAnimations();
				}
				break;
			}
		}
	}
}
IMPLEMENT_CLASS(UWing)
void UWing::AttachToComponent(USkeletalMeshComponent* parent,const FString& socket)
{
    if(!parent||!parent->SkeletalMesh||!SkelMeshComponent||parent==SkelMeshComponent||!socket.Len()) return;
    const FName point(*socket);
    if(parent->SkeletalMesh->FindSocket(point)) parent->AttachComponentToSocket(SkelMeshComponent,point);
    else if(parent->MatchRefBone(point)!=INDEX_NONE) parent->AttachComponent(SkelMeshComponent,point);
}
void UWing::DetachToComponent(USkeletalMeshComponent* parent)
{
    if(parent && SkelMeshComponent && parent!=SkelMeshComponent) parent->DetachComponent(SkelMeshComponent);
}
void UWing::ExchangeMaterials(UAvatarData* avatar)
{
    if(!avatar||!SkelMeshComponent||!SkelMeshComponent->SkeletalMesh)return;
    const INT count=Min(avatar->Materials.Num(),SkelMeshComponent->SkeletalMesh->Materials.Num());
    for(INT i=0;i<count;++i)if(avatar->Materials(i))SkelMeshComponent->SetMaterial(i,avatar->Materials(i));
}
void UWing::ChangeMaterials(const FString& material)
{
    if(!SkelMeshComponent||!SkelMeshComponent->SkeletalMesh)return;
    if(!material.Len()){ExchangeMaterials(CacheAvatarData);return;}
    UMaterialInterface* change=Cast<UMaterialInterface>(UObject::StaticLoadObject(UMaterialInterface::StaticClass(),NULL,*material,NULL,LOAD_NoWarn|LOAD_Quiet,NULL));
    if(change)for(INT i=0;i<SkelMeshComponent->SkeletalMesh->Materials.Num();++i)SkelMeshComponent->SetMaterial(i,change);
}


void UWing::RefreshMountAnimSet(class UAvatarData* MountAvatar)
{
	if(MountAvatar != NULL)
	{

		for(INT i = 0; i < MountAvatar->WeaponAnimSetPairs.Num(); ++i)
		{
			if(EWT_Weapon_0 == MountAvatar->WeaponAnimSetPairs(i).WeaponType)
			{
				if(SkelMeshComponent != NULL && MountAvatar->WeaponAnimSetPairs(i).AnimSets.Num() > 0)
				{
					SkelMeshComponent->AnimSets.Remove(0, SkelMeshComponent->AnimSets.Num());
					for(INT j = 0; j < MountAvatar->WeaponAnimSetPairs(i).AnimSets.Num(); ++j)
					{	
						SkelMeshComponent->AnimSets.AddItem(MountAvatar->WeaponAnimSetPairs(i).AnimSets(j));
					}
					SkelMeshComponent->UpdateAnimations();
				}
				break;
			}
		}
	}
}
