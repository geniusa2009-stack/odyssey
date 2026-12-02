// Platform secure storage for the one secret the client keeps between launches: the refresh token.
// Android: Android Keystore AES-GCM (see OdysseyAccount_UPL.xml). Other platforms: memory only
// (the session is not restored after a restart rather than writing a token in plaintext).
#pragma once

#include "CoreMinimal.h"

class FOdysseySecureStore
{
public:
	static bool IsPersistent();  // true where values survive an app restart
	static bool Put(const FString& Key, const FString& Value);
	static FString Get(const FString& Key);
	static void Remove(const FString& Key);
};
