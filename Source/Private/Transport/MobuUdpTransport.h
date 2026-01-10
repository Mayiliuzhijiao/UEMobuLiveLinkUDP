#pragma once
#include <string>
#include <vector>
#include <cstdint>

class FMobuUdpTransport
{
public:
	FMobuUdpTransport();
	~FMobuUdpTransport();

	bool Start(const char* Ip, int Port);
	void Stop();

	// Type: 1=SkeletonStatic, 2=AnimationFrame
	bool SendJson(uint16_t Type, const std::string& Subject, const std::string& JsonUtf8);

private:
	void* SocketHandle = nullptr; // SOCKET on Windows
	bool bStarted = false;

	uint32_t DestAddr = 0;
	uint16_t DestPort = 0;
};

