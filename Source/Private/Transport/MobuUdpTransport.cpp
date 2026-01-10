#include "MobuUdpTransport.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#endif

static void WriteU16(std::vector<uint8_t>& Out, uint16_t V)
{
	Out.push_back((uint8_t)(V & 0xFF));
	Out.push_back((uint8_t)((V >> 8) & 0xFF));
}
static void WriteU32(std::vector<uint8_t>& Out, uint32_t V)
{
	Out.push_back((uint8_t)(V & 0xFF));
	Out.push_back((uint8_t)((V >> 8) & 0xFF));
	Out.push_back((uint8_t)((V >> 16) & 0xFF));
	Out.push_back((uint8_t)((V >> 24) & 0xFF));
}

FMobuUdpTransport::FMobuUdpTransport() {}
FMobuUdpTransport::~FMobuUdpTransport() { Stop(); }

bool FMobuUdpTransport::Start(const char* Ip, int Port)
{
#ifdef _WIN32
	WSADATA Wsa;
	if (WSAStartup(MAKEWORD(2, 2), &Wsa) != 0) return false;

	SOCKET S = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (S == INVALID_SOCKET) return false;

	sockaddr_in Addr{};
	Addr.sin_family = AF_INET;
	Addr.sin_port = htons((u_short)Port);
	if (inet_pton(AF_INET, Ip, &Addr.sin_addr) != 1)
	{
		closesocket(S);
		return false;
	}

	SocketHandle = (void*)S;
	DestAddr = Addr.sin_addr.S_un.S_addr;
	DestPort = (uint16_t)Port;
	bStarted = true;
	return true;
#else
	return false;
#endif
}

void FMobuUdpTransport::Stop()
{
#ifdef _WIN32
	if (SocketHandle)
	{
		closesocket((SOCKET)SocketHandle);
		SocketHandle = nullptr;
	}
	WSACleanup();
#endif
	bStarted = false;
}

bool FMobuUdpTransport::SendJson(uint16_t Type, const std::string& Subject, const std::string& JsonUtf8)
{
	if (!bStarted || !SocketHandle) return false;

	std::vector<uint8_t> Packet;
	Packet.reserve(4 + 2 + 2 + 4 + 4 + Subject.size() + JsonUtf8.size());

	// Magic "MLLK"
	Packet.push_back('M'); Packet.push_back('L'); Packet.push_back('L'); Packet.push_back('K');
	// Version=1
	WriteU16(Packet, 1);
	WriteU16(Packet, Type);

	WriteU32(Packet, (uint32_t)Subject.size());
	WriteU32(Packet, (uint32_t)JsonUtf8.size());

	Packet.insert(Packet.end(), Subject.begin(), Subject.end());
	Packet.insert(Packet.end(), JsonUtf8.begin(), JsonUtf8.end());

#ifdef _WIN32
	sockaddr_in To{};
	To.sin_family = AF_INET;
	To.sin_port = htons((u_short)DestPort);
	To.sin_addr.S_un.S_addr = DestAddr;

	int Sent = sendto((SOCKET)SocketHandle, (const char*)Packet.data(), (int)Packet.size(), 0, (sockaddr*)&To, sizeof(To));
	return Sent == (int)Packet.size();
#else
	return false;
#endif
}
