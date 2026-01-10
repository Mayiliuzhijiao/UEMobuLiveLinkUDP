#pragma once

#include "CoreMinimal.h"

class FSocket;
class FRunnable;
class FRunnableThread;

class FMobuHelloReceiver
{
public:
	struct FHelloInfo
	{
		FString SenderIp;
		int32   UeListenPort = 15000;
		FString Subject = TEXT("*");
	};

	using FOnHello = TFunction<void(const FHelloInfo&)>;

	FMobuHelloReceiver(int32 InListenPort, FOnHello InOnHello);
	~FMobuHelloReceiver();

	bool Start();
	void Stop();

private:
	int32 ListenPort = 15001;
	FOnHello OnHello;

	FRunnableThread* Thread = nullptr;
	class FHelloRunnable* Runnable = nullptr;
};

