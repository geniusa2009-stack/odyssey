#include "OdysseySecureStore.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#include "Android/AndroidJavaEnv.h"
#endif

namespace
{
	// Non-Android fallback: process memory only.
	TMap<FString, FString>& MemoryStore()
	{
		static TMap<FString, FString> Store;
		return Store;
	}
}

bool FOdysseySecureStore::IsPersistent()
{
	return PLATFORM_ANDROID != 0;
}

#if PLATFORM_ANDROID
namespace
{
	jmethodID Method(JNIEnv* Env, const char* Name, const char* Sig)
	{
		return FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, Name, Sig, false);
	}
}
#endif

bool FOdysseySecureStore::Put(const FString& Key, const FString& Value)
{
#if PLATFORM_ANDROID
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		static jmethodID PutId = Method(Env, "AndroidThunkJava_OdysseySecurePut", "(Ljava/lang/String;Ljava/lang/String;)Z");
		if (PutId)
		{
			auto JKey = FJavaHelper::ToJavaString(Env, Key);
			auto JValue = FJavaHelper::ToJavaString(Env, Value);
			return FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, PutId, *JKey, *JValue);
		}
	}
	return false;
#else
	MemoryStore().Add(Key, Value);
	return true;
#endif
}

FString FOdysseySecureStore::Get(const FString& Key)
{
#if PLATFORM_ANDROID
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		static jmethodID GetId = Method(Env, "AndroidThunkJava_OdysseySecureGet", "(Ljava/lang/String;)Ljava/lang/String;");
		if (GetId)
		{
			auto JKey = FJavaHelper::ToJavaString(Env, Key);
			jstring JResult = static_cast<jstring>(Env->CallObjectMethod(FJavaWrapper::GameActivityThis, GetId, *JKey));
			return FJavaHelper::FStringFromLocalRef(Env, JResult);
		}
	}
	return FString();
#else
	const FString* Found = MemoryStore().Find(Key);
	return Found ? *Found : FString();
#endif
}

void FOdysseySecureStore::Remove(const FString& Key)
{
#if PLATFORM_ANDROID
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		static jmethodID RemoveId = Method(Env, "AndroidThunkJava_OdysseySecureRemove", "(Ljava/lang/String;)V");
		if (RemoveId)
		{
			auto JKey = FJavaHelper::ToJavaString(Env, Key);
			FJavaWrapper::CallVoidMethod(Env, FJavaWrapper::GameActivityThis, RemoveId, *JKey);
		}
	}
#else
	MemoryStore().Remove(Key);
#endif
}
