#include "Object.h"

#include <mutex>
#include <unordered_map>

#include "addresses.h"

#include "Class.h"
#include "KismetSystemLibrary.h"
#include "UObjectArray.h"
#include "Package.h"

// GetProperty(name) is called by name from the bots' per-frame code (SetPawnBit, GetPawnBitOn, ...). Every call walked the whole class chain and turned each property's
// name into a string through a ProcessEvent of KismetStringLibrary.Conv_NameToString (FName::ToString, UnrealNames.cpp): about 370 engine calls and 130 us per lookup,
// and the string it makes is never freed. That was a third of the bots' time (measured 2026-12-18 with -BOT_PROF=1). A class's properties never change, so the answer
// (also "not there") is kept per class and name, and only the first lookup walks.
static void* WalkProperty(UClass* Class, const std::string& ChildName, bool bWarnIfNotFound)
{
	for (auto CurrentClass = Class; CurrentClass; CurrentClass = *(UClass**)(__int64(CurrentClass) + Offsets::SuperStruct))
	{
		void* Property = *(void**)(__int64(CurrentClass) + Offsets::Children);

		if (Property)
		{
			std::string PropName = GetFNameOfProp(Property)->ToString();

			while (Property)
			{
				if (PropName == ChildName)
				{
					return Property;
				}

				Property = GetNext(Property);
				PropName = Property ? GetFNameOfProp(Property)->ToString() : "";
			}
		}
	}

	if (bWarnIfNotFound)
		LOG_WARN(LogFinder, "Unable to find0{}", ChildName);

	return nullptr;
}

static void* FindPropertyCached(UClass* Class, const std::string& ChildName, bool bWarnIfNotFound)
{
	static std::mutex Lock;
	static std::unordered_map<UClass*, std::unordered_map<std::string, void*>> Cache;

	{
		std::lock_guard<std::mutex> Guard(Lock);
		auto PerClass = Cache.find(Class);

		if (PerClass != Cache.end())
		{
			auto Found = PerClass->second.find(ChildName);

			if (Found != PerClass->second.end())
				return Found->second;
		}
	}

	void* Property = WalkProperty(Class, ChildName, bWarnIfNotFound); // not under the lock: the walk calls into the engine

	std::lock_guard<std::mutex> Guard(Lock);
	Cache[Class][ChildName] = Property;
	return Property;
}

void* UObject::GetProperty(const std::string& ChildName, bool bWarnIfNotFound) const
{
	return FindPropertyCached(ClassPrivate, ChildName, bWarnIfNotFound);
}



void* UObject::GetPropertyFunc(const std::string& ChildName, bool bWarnIfNotFound)
{
	auto Func = (UFunction*)this;
	void* Property = *(void**)(__int64(Func) + Offsets::Children);

	if (Property)
	{
		// LOG_INFO(LogDev, "Reading prop name..");

		std::string PropName = GetFNameOfProp(Property)->ToString();

		// LOG_INFO(LogDev, "PropName: {}", PropName);

		if (PropName == ChildName)
		{
			return Property;
		}

		while (Property)
		{
			if (PropName == ChildName)
			{
				return Property;
			}

			Property = GetNext(Property);
			PropName = Property ? GetFNameOfProp(Property)->ToString() : "";
		}
	}

	if (bWarnIfNotFound)
		LOG_WARN(LogFinder, "Unable to find3{}", ChildName);

	return nullptr;
}

void* UObject::GetProperty(const std::string& ChildName, bool bWarnIfNotFound)
{
	return FindPropertyCached(ClassPrivate, ChildName, bWarnIfNotFound);
}

int UObject::GetOffset(const std::string& ChildName, bool bWarnIfNotFound)
{
	auto Property = GetProperty(ChildName, bWarnIfNotFound);

	if (!Property)
		return -1;

	return *(int*)(__int64(Property) + Offsets::Offset_Internal);
}

int UObject::GetOffset(const std::string& ChildName, bool bWarnIfNotFound) const
{
	auto Property = GetProperty(ChildName, bWarnIfNotFound);

	if (!Property)
		return -1;

	return  *(int*)(__int64(Property) + Offsets::Offset_Internal);
}

int UObject::GetOffsetFunc(const std::string& ChildName, bool bWarnIfNotFound)
{
	auto Property = GetPropertyFunc(ChildName, bWarnIfNotFound);

	if (!Property)
		return -1;

	return  *(int*)(__int64(Property) + Offsets::Offset_Internal);
}

void* UObject::GetInterfaceAddress(UClass* InterfaceClass)
{
	static void* (*GetInterfaceAddressOriginal)(UObject* a1, UClass* a2) = decltype(GetInterfaceAddressOriginal)(Addresses::GetInterfaceAddress);
	return GetInterfaceAddressOriginal(this, InterfaceClass);
}

bool UObject::ReadBitfieldValue(int Offset, uint8_t FieldMask)
{
	return ReadBitfield(this->GetPtr<PlaceholderBitfield>(Offset), FieldMask);
}

void UObject::SetBitfieldValue(int Offset, uint8_t FieldMask, bool NewValue)
{
	SetBitfield(this->GetPtr<PlaceholderBitfield>(Offset), FieldMask, NewValue);
}

std::string UObject::GetPathName() const
{
	return UKismetSystemLibrary::GetPathName(this).ToString();
}

std::string UObject::GetFullName() const
{
	return ClassPrivate ? ClassPrivate->GetName() + " " + UKismetSystemLibrary::GetPathName(this).ToString() : "NoClassPrivate";
}

UPackage* UObject::GetOutermost() const
{
	UObject* Top = (UObject*)this;
	for (;;)
	{
		UObject* CurrentOuter = Top->GetOuter();
		if (!CurrentOuter)
		{
			return Cast<UPackage>(Top);
		}
		Top = CurrentOuter;
	}
}

bool UObject::IsA(UStruct* otherClass) const
{
	UStruct* super = ClassPrivate;

	while (super)
	{
		if (otherClass == super)
			return true;

		super = super->GetSuperStruct();
	}

	return false;
}

UFunction* UObject::FindFunction(const std::string& ShortFunctionName)
{
	// We could also loop through children.
	
	UStruct* super = ClassPrivate;

	while (super)
	{
		if (auto Func = FindObject<UFunction>(super->GetPathName() + "." + ShortFunctionName))
			return Func;

		super = super->GetSuperStruct();
	}

	return nullptr;
}

/* class UClass* UObject::StaticClass()
{
	static auto Class = FindObject<UClass>(L"/Script/CoreUObject.Object");
	return Class;
} */

void UObject::AddToRoot()
{
	auto Item = GetItemByIndex(InternalIndex);

	if (!Item)
	{
		LOG_INFO(LogDev, "Invalid item");
		return;
	}

	Item->SetRootSet();
}

bool UObject::IsValidLowLevel()
{
	if (this == nullptr)
	{
		// UE_LOG(LogUObjectBase, Warning, TEXT("NULL object"));
		return false;
	}
	if (!RebootIsReadable(this, 8)) // IsBadReadPtr faults under Wine instead of returning TRUE
	{
		return false;
	}
	if (!ClassPrivate)
	{
		// UE_LOG(LogUObjectBase, Warning, TEXT("Object is not registered"));
		return false;
	}
	return ChunkedObjects ? ChunkedObjects->IsValid(this) : UnchunkedObjects ? UnchunkedObjects->IsValid(this) : false;
}

FORCEINLINE bool UObject::IsPendingKill() const
{
	return ChunkedObjects ? ChunkedObjects->GetItemByIndex(InternalIndex)->IsPendingKill() : UnchunkedObjects ? UnchunkedObjects->GetItemByIndex(InternalIndex)->IsPendingKill() : false;
}