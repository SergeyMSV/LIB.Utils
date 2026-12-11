#include "utilsPacketGSMMux.h"

#include "utilsCRC.h"

namespace utils
{
namespace packet
{
namespace gsm
{
namespace cinterion // BGS2R1
{
namespace mux
{

constexpr std::uint8_t kContainerSTX = 0xF9;
constexpr std::uint8_t kContainerETX = 0xF9;

static std::uint8_t CalcFSC(const std::vector<std::uint8_t>& data, std::size_t stxPos = 0)
{
	const std::size_t startIndex = stxPos + 1;
	return utils::crc::CRC08_GSM0710FCS(data.begin() + startIndex, data.begin() + startIndex + 3); // 3 = sizeof(Address) + sizeof(Control) + sizeof(Length)
}

std::vector<std::uint8_t> FindPacket(std::vector<std::uint8_t>& receivedData)
{
	std::vector<std::uint8_t> Packet;

	std::size_t ReceivedStxPos = 0;

	while (true)
	{
		for (; ReceivedStxPos < receivedData.size(); ++ReceivedStxPos)
		{
			if (receivedData[ReceivedStxPos] == kContainerSTX)
				break;
		}

		if (ReceivedStxPos >= receivedData.size())
			break;

		if (receivedData.size() - ReceivedStxPos < kContainerSize)
			break;

		tPacketFieldLength FieldLength;
		FieldLength.Value = receivedData[ReceivedStxPos + 3];

		std::size_t PayloadLength = FieldLength.Field.Length;
		// The length indicator specifies the length of the following information field.
		// As the maximum frame size N1 is 98 bytes and cannot be changed the E/A bit is always 1.
		// The setting E/A = 0 defined in GSM 07.10 for a frame size greater than 127 bytes is not supported.
		// See also Section 3.1.2 for details on the maximum frame size.
		const bool isLength2Bytes = FieldLength.Field.EA == 0;
		if (isLength2Bytes)
			PayloadLength |= receivedData[ReceivedStxPos + 4];

		if (PayloadLength > kContainerFrameSizeMax)
		{
			++ReceivedStxPos;
			continue;
		}

		const std::size_t PacketLength = PayloadLength + kContainerSize + (isLength2Bytes ? 1 : 0);

		if (PacketLength > receivedData.size() - ReceivedStxPos)
		{
			++ReceivedStxPos;
			continue;
		}

		if (receivedData[ReceivedStxPos + PacketLength - 1] != kContainerETX)
		{
			++ReceivedStxPos;
			continue;
		}

		const std::uint8_t FCSReceived = receivedData[ReceivedStxPos + PacketLength - 2];
		const std::uint8_t FCS = CalcFSC(receivedData, ReceivedStxPos);
		if (FCSReceived != FCS)
		{
			++ReceivedStxPos;
			continue;
		}

		Packet = std::vector<std::uint8_t>(receivedData.begin() + ReceivedStxPos, receivedData.begin() + ReceivedStxPos + PacketLength);
		receivedData.erase(receivedData.begin(), receivedData.begin() + ReceivedStxPos + PacketLength);
		break;
	}

	return Packet;
}
///////////////////////////////////////////////////////////////////////////////////////////////////
tPacket::tPacket()
{
	m_Address.Value = 0;
	m_Control.Value = 0;
}

tPacket::tPacket(tPacketFieldControlFrameType frameType, bool command, std::uint8_t dlci)
{
	m_Address.Value = 0;

	m_Address.Field.EA = 1;
	m_Address.Field.CR = (command ? 1 : 0);
	m_Address.Field.DLCI = dlci;

	m_Control.Value = 0;

	m_Control.FrameType = frameType;

	m_Control.Field.PF = 1; // For each DLCI, only one frame with P = 1 may ever be expected. (wm01_mux_guide_v13.pdf p.27)
}

tPacket::tPacket(tPacketFieldControlFrameType frameType, bool command, std::uint8_t dlci, std::vector<std::uint8_t>& payload)
{
	m_Address.Value = 0;

	m_Address.Field.EA = 1;
	m_Address.Field.CR = (command ? 1 : 0);
	m_Address.Field.DLCI = dlci;

	m_Control.Value = 0;

	m_Control.FrameType = frameType;

	m_Control.Field.PF = 1; // For each DLCI, only one frame with P = 1 may ever be expected. (wm01_mux_guide_v13.pdf p.27)

	m_Payload = payload;
}

bool tPacket::TryParse(const std::vector<std::uint8_t>& packetRaw, tPacket& packet)
{
	if (packetRaw.size() < kContainerSize)
		return false;

	tPacket Pack; // (payload);

	int Index = 1;

	Pack.m_Address.Value = packetRaw[Index++];
	Pack.m_Control.Value = packetRaw[Index++];

	tPacketFieldLength Length;
	Length.Value = packetRaw[Index++];

	const int PayloadSize = Length.Field.Length;
	if (packetRaw.size() < kContainerSize + PayloadSize)
		return false;

	////In case of Cinterion BGS2 it should be 1
	//if (Length.Field.EA == 0)//E/A = 0: two octets for the Length Indicator
	//{
	//	Length.Value = packetRaw[Index++];

	//	PayloadSize += (Length.Field.Length << 8);
	//}

	Pack.m_Payload = std::vector<std::uint8_t>(PayloadSize);

	for (int i = 0; i < PayloadSize; ++i)
	{
		Pack.m_Payload[i] = packetRaw[Index++];
	}

	const std::uint8_t FCS = CalcFSC(packetRaw);
	if (FCS == packetRaw[Index++])
	{
		packet = Pack;
		return true;
	}

	return false;
}

std::vector<std::uint8_t> tPacket::ToVector()
{
	std::vector<std::uint8_t> Packet;

	Packet.reserve(kContainerSize + m_Payload.size());

	Packet.push_back(kContainerSTX);
	Packet.push_back(m_Address.Value);
	Packet.push_back(m_Control.Value);

	tPacketFieldLength Length;
	Length.Value = 0;

	Length.Field.EA = 1; // In case of Cinterion BGS2 it should be 1
	Length.Field.Length = m_Payload.size();

	Packet.push_back(Length.Value);

	Packet.insert(Packet.end(), m_Payload.begin(), m_Payload.end());

	const std::uint8_t FCS = CalcFSC(Packet);
	Packet.push_back(FCS);

	Packet.push_back(kContainerETX);

	return Packet;
}

/*std::vector<char> MakePacket(std::vector<char>& payload)
{
	std::vector<char> Packet;

	Packet.push_back('A');
	Packet.push_back('T');

	Packet.insert(Packet.end(), payload.begin(), payload.end());

	Packet.push_back(0x0D);//<CR>
	Packet.push_back(0x0A);//<LF>

	return Packet;
}
///////////////////////////////////////////////////////////////////////////////////////////////////
bool CompareMessage(std::vector<char> payload, char* constMsg)
{
	unsigned int Size = strlen(constMsg);

	if (payload.size() >= Size)
	{
		for (unsigned int i = 0; i < Size; ++i)
		{
			if (constMsg[i] != payload[i])
			{
				return false;
			}
		}
	}
	else
	{
		return false;
	}

	return true;
}*/
///////////////////////////////////////////////////////////////////////////////////////////////////
}
}
}
}
}
