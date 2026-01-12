#include "MobuHelloReceiver.h"

#include "Sockets.h"
#include "SocketSubsystem.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "Misc/ScopeLock.h"

#include <atomic>
#include <thread>
#include <chrono>

#pragma warning(push)
#pragma warning(disable:4263 4264)
#include <fbsdk/fbsdk.h>
#pragma warning(pop)

static bool ReadU16LE(const uint8* Data, int32 Size, int32& Offset, uint16& Out)
{
	if (Offset + 2 > Size) return false;
	Out = (uint16)Data[Offset] | ((uint16)Data[Offset + 1] << 8);
	Offset += 2;
	return true;
}

static bool ReadU32LE(const uint8* Data, int32 Size, int32& Offset, uint32& Out)
{
	if (Offset + 4 > Size) return false;
	Out = (uint32)Data[Offset]
		| ((uint32)Data[Offset + 1] << 8)
		| ((uint32)Data[Offset + 2] << 16)
		| ((uint32)Data[Offset + 3] << 24);
	Offset += 4;
	return true;
}

// 很粗糙但够用：从 {"ue_listen_port":15000} 里提取端口
static int32 ExtractPortFromJson(const FString& Json, int32 DefaultPort)
{
	int32 KeyPos = Json.Find(TEXT("ue_listen_port"));
	if (KeyPos == INDEX_NONE) return DefaultPort;

	int32 Colon = Json.Find(TEXT(":"), ESearchCase::IgnoreCase, ESearchDir::FromStart, KeyPos);
	if (Colon == INDEX_NONE) return DefaultPort;

	int32 i = Colon + 1;
	while (i < Json.Len() && (Json[i] == ' ' || Json[i] == '\t')) ++i;

	int32 Start = i;
	while (i < Json.Len() && Json[i] >= '0' && Json[i] <= '9') ++i;

	if (i > Start)
	{
		return FCString::Atoi(*Json.Mid(Start, i - Start));
	}
	return DefaultPort;
}

class FHelloRunnable : public FRunnable
{
public:
	FHelloRunnable(FString InIpAddress, int32 InPort, FMobuHelloReceiver::FOnHello InCb)
		: IpAddress(InIpAddress), Port(InPort), Cb(MoveTemp(InCb)) {
	}

	bool Init() override
	{
		ISocketSubsystem* S = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (!S) return false;

		Socket = S->CreateSocket(NAME_DGram, TEXT("MobuHelloListen"), false);
		if (!Socket) return false;

		Socket->SetReuseAddr(true);
		Socket->SetNonBlocking(true);

		TSharedRef<FInternetAddr> Addr = S->CreateInternetAddr();
		//Addr->SetAnyAddress();
		bool bIsValid = false;
		Addr->SetIp(*IpAddress, bIsValid);
		Addr->SetPort(Port);

		if (!Socket->Bind(*Addr))
		{
			Socket->Close();
			S->DestroySocket(Socket);
			Socket = nullptr;
			return false;
		}
		return true;
	}

	uint32 Run() override
	{
		ISocketSubsystem* S = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		TSharedRef<FInternetAddr> From = S->CreateInternetAddr();

		//while (!bStop)
		//{
		//	uint8 Buf[2048];
		//	int32 Bytes = 0;

		//	if (Socket && Socket->RecvFrom(Buf, sizeof(Buf), Bytes, *From))
		//	{
		//		if (Bytes >= 16 && Buf[0] == 'M' && Buf[1] == 'L' && Buf[2] == 'L' && Buf[3] == 'K')
		//		{
		//			int32 Off = 4;
		//			uint16 Ver = 0, Type = 0;
		//			uint32 SubLen = 0, JsonLen = 0;

		//			if (!ReadU16LE(Buf, Bytes, Off, Ver)) continue;
		//			if (!ReadU16LE(Buf, Bytes, Off, Type)) continue;
		//			if (!ReadU32LE(Buf, Bytes, Off, SubLen)) continue;
		//			if (!ReadU32LE(Buf, Bytes, Off, JsonLen)) continue;

		//			// Type=100 为 hello
		//			if (Type != 100) continue;

		//			if (Off + (int32)SubLen + (int32)JsonLen > Bytes) continue;

		//			FString Subject = FString(UTF8_TO_TCHAR((const char*)(Buf + Off)));
		//			Subject = Subject.Left((int32)SubLen);
		//			Off += (int32)SubLen;

		//			FString Json = FString(UTF8_TO_TCHAR((const char*)(Buf + Off)));
		//			Json = Json.Left((int32)JsonLen);

		//			FMobuHelloReceiver::FHelloInfo Info;
		//			Info.Subject = Subject;
		//			Info.SenderIp = From->ToString(false);
		//			Info.UeListenPort = ExtractPortFromJson(Json, 15000);

		//			if (Cb) Cb(Info);
		//		}
		//	}

		//	std::this_thread::sleep_for(std::chrono::milliseconds(10));
		//}
		uint32 PendingSize = 0;

		while (!bStop.load())
		{
			while (Socket && Socket->HasPendingData(PendingSize))
			{
				uint8 Buf[2048];
				int32 Bytes = 0;

				if (!Socket->RecvFrom(Buf, FMath::Min<uint32>(PendingSize, sizeof(Buf)), Bytes, *From))
				{
					break;
				}

				// ✅ 无条件打一次：先确认到底有没有收到包
				//FBTrace("HelloReceiver got %d bytes from %s\n",
				//	Bytes,
				//	(const char*)TCHAR_TO_UTF8(*From->ToString(true)));

				if (Bytes < 16) continue;

				if (!(Buf[0] == 'M' && Buf[1] == 'L' && Buf[2] == 'L' && Buf[3] == 'K'))
				{
					FBTrace("HelloReceiver: bad magic\n");
					continue;
				}

				int32 Off = 4;
				uint16 Ver = 0, Type = 0;
				uint32 SubLen = 0, JsonLen = 0;

				if (!ReadU16LE(Buf, Bytes, Off, Ver)) continue;
				if (!ReadU16LE(Buf, Bytes, Off, Type)) continue;
				if (!ReadU32LE(Buf, Bytes, Off, SubLen)) continue;
				if (!ReadU32LE(Buf, Bytes, Off, JsonLen)) continue;

				//FBTrace("HelloReceiver header: ver=%u type=%u sub=%u json=%u\n", Ver, Type, SubLen, JsonLen);

				if (Type != 100) continue;
				if (Off + (int32)SubLen + (int32)JsonLen > Bytes) continue;

				// ✅ 安全的 UTF8 转换（按长度，不依赖 0 结尾）
				const ANSICHAR* SubPtr = (const ANSICHAR*)(Buf + Off);
				FUTF8ToTCHAR SubConv(SubPtr, (int32)SubLen);
				FString Subject(SubConv.Length(), SubConv.Get());
				Off += (int32)SubLen;

				const ANSICHAR* JsonPtr = (const ANSICHAR*)(Buf + Off);
				FUTF8ToTCHAR JsonConv(JsonPtr, (int32)JsonLen);
				FString Json(JsonConv.Length(), JsonConv.Get());

				FMobuHelloReceiver::FHelloInfo Info;
				Info.Subject = Subject;
				Info.SenderIp = From->ToString(false);
				Info.UeListenPort = ExtractPortFromJson(Json, 15000);

				//FBTrace("HELLO parsed: sender=%s ue_port=%d subject=%s\n",
				//	(const char*)TCHAR_TO_UTF8(*Info.SenderIp),
				//	Info.UeListenPort,
				//	(const char*)TCHAR_TO_UTF8(*Info.Subject));

				if (Cb) 
				{
					Cb(Info);
				}
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}

		return 0;
	}

	void Stop() override
	{ 
		bStop = true; 

		if (Socket)
		{
			Socket->Close();
			ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);
			Socket = nullptr;
		}
	}

	~FHelloRunnable() override
	{

	}

private:
	int32 Port = 15001;
	FString IpAddress;
	FMobuHelloReceiver::FOnHello Cb;

	FSocket* Socket = nullptr;
	std::atomic<bool> bStop{ false };
};

FMobuHelloReceiver::FMobuHelloReceiver(const FString& InBindIp, int32 InListenPort, FOnHello InOnHello)
	: BindIp(InBindIp)
	, ListenPort(InListenPort)
	, OnHello(MoveTemp(InOnHello))
{


}

FMobuHelloReceiver::~FMobuHelloReceiver()
{
	Stop();
}

bool FMobuHelloReceiver::Start()
{
	if (Thread) return true;

	Runnable = new FHelloRunnable(BindIp, ListenPort, OnHello);
	Thread = FRunnableThread::Create(Runnable, TEXT("MobuHelloReceiver"));
	return Thread != nullptr;
}

void FMobuHelloReceiver::Stop()
{
	if (Thread)
	{
		Runnable->Stop();
		Thread->WaitForCompletion();
		delete Thread;
		Thread = nullptr;

		delete Runnable;
		Runnable = nullptr;
	}
}
