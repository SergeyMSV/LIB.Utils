#include <utilsPacketGSMMux.h>

#include "utilsTest.h"

#include <algorithm>
#include <iostream>
#include <iomanip>

namespace utils
{

template<class TPacket>
static void UnitTest_PacketParse(const std::string& a_name, std::vector<std::uint8_t> a_packetRaw, const std::vector<std::uint8_t>& a_packetRes)
{
	typename TPacket::payload_value_type PacketFoundData;

	std::optional<TPacket> PacketFoundOpt = TPacket::Find(a_packetRaw);
	if (PacketFoundOpt.has_value())
	{
		const std::vector<std::uint8_t> PacketFoundVec = PacketFoundOpt->ToVector();
		PacketFoundData = PacketFoundOpt->GetPayloadValue();
	}

	TPacket Packet2(std::move(PacketFoundData));
	std::vector<std::uint8_t> packetRestored = Packet2.ToVector();

	utils::test::RESULT(a_name, a_packetRes == packetRestored);
}

template<class TPacket>
static void UnitTest_PacketParse(const std::string& a_name, const std::vector<std::uint8_t>& a_packetRaw)
{
	UnitTest_PacketParse<TPacket>(a_name, a_packetRaw, a_packetRaw);
}

void UnitTest_PacketGSMMux()
{
	std::cout << "\n""utils::packet::gsm::mux\n";

	using namespace utils::packet::gsm_mux;

	UnitTest_PacketParse<tPacketGSMMuxBGS2>("a packet without payload", { 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 });
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("a packet without payload, rubbish 1", { 0xF9, 0xF9, 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9, 0xF9, 0x03, 0xF9 }, { 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 });
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("a packet without payload, rubbish 2", { 0xF9, 0x03, 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 }, { 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 });
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("a packet without payload, rubbish 3", { 0xF9, 0xF9, 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 }, { 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 });
	

	// Control-plane frames (EA=1 in Address, DLCI=0 = control channel, CR=0 = response)
	// UA = 0x63, Control=0x23 (PF=1, FrameType=UA), Length=0x00, FCS(0x00,0x23)=0xC5
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("UA control-frame", { 0xF9, 0x00, 0x23, 0x00, 0xC5, 0xF9 });

	// DM = 0x0F, Control=0x0F (PF=1, FrameType=DM), Length=0x00, FCS(0x00,0x0F)=0xA4
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("DM control-frame", { 0xF9, 0x00, 0x0F, 0x00, 0xA4, 0xF9 });

	// DISC = 0x43, Control=0x43 (PF=1, FrameType=DISC), Length=0x00, FCS(0x00,0x43)=0x82
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("DISC control-frame", { 0xF9, 0x00, 0x43, 0x00, 0x82, 0xF9 });

	// UIH DLCI=0 with payload (control command with data)
	// Address=0x01 (EA=1, CR=1, DLCI=0), Control=0xEF (PF=1, UIH), Length=0x02
	// FCS("Test") = CRC08("Test") = 0x97
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("UIH control-channel with payload", { 0xF9, 0x01, 0xEF, 0x02, 0x97, 0xF9 });

	// UIH DLCI=4 with payload "ABC6"
	// Address=0x13 (EA=1, CR=1, DLCI=4), Control=0xEF, Length=0x04, FCS(0xEF,"ABC6")=0xCC
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("UIH DLCI=4 payload ABC6", { 0xF9, 0x13, 0xEF, 0x04, 0xCC, 0xF9 });

	// UIH DLCI=1 with empty payload
	// Address=0x09 (EA=1, CR=1, DLCI=1), Control=0xEF, Length=0x00, FCS(0xEF)=0x99
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("UIH DLCI=1 no payload", { 0xF9, 0x09, 0xEF, 0x00, 0x99, 0xF9 });

	// Multiple packets with rubbish between
	// Packet1: F9 13 EF 04 CC F9, then rubbish: F9 03 F9, then Packet2: F9 03 73 01 D7 F9
	UnitTest_PacketParse<tPacketGSMMuxBGS2>("UIH DLCI=4 with rubbish before",
		{ 0xF9, 0x03, 0xF9, 0xF9, 0x13, 0xEF, 0x04, 0xCC, 0xF9 },
		{ 0xF9, 0x13, 0xEF, 0x04, 0xCC, 0xF9 });

	// Packet with 2-byte length indicator (payload > 127)
	{
		// Build packet with 128-byte payload manually
		std::vector<std::uint8_t> data;
		data.push_back(0xF9); // STX
		data.push_back(0x03); // Address: EA=1, CR=1, DLCI=4 (0x03 | 0x00 = 0x03, actually CR=1 → 0x03 | (1<<1) | (4) = 0x13)
		// Let me build it properly:
		// Address: EA=1, CR=1, DLCI=4 → 0b01_01_00011 = 0x13
		data[1] = 0x13;
		// Control: PF=1, UIH=0xEF → 0b1110_1111 = 0xEF
		data.push_back(0xEF);
		// Length 2-byte: EA=0 (length=128), length=128 = 0x00 | (1 << 7)
		// 1st octet: EA=0, lower 7 bits of 128 = 0 → 0x00
		data.push_back(0x00);
		// 2nd octet: EA=1, upper 7 bits of 128 = 1 → 0x81
		data.push_back(0x81);

		// payload = 128 bytes: 0x00..0x7F
		for (int i = 0; i < 128; ++i)
			data.push_back(static_cast<std::uint8_t>(i));

		// FCS over bytes 1..131 (Address + Control + Length1 + Length2 + payload)
		data.push_back(utils::crc::CRC08_GSM0710FCS(data.begin() + 1, data.end()));
		data.push_back(0xF9); // ETX

		UnitTest_PacketParse<tPacketGSMMuxBGS2>("UIH DLCI=4 payload 128 bytes", data);
	}

	using namespace utils::packet::gsm::mux;

	//Test ToVector - TryParse
	{
		tPacket Packet(tPacketFieldControlFrameType::SABM, true, 4);

		std::vector<std::uint8_t> PacketVector = Packet.ToVector();

		tPacket Packet_Decoded;

		bool Result = tPacket::TryParse(PacketVector, Packet_Decoded);

		utils::test::RESULT("ToVector - TryParse", Result);
	}

	//Test Find: packet1
	{
		std::uint8_t Data[] = { 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 };

		std::vector<std::uint8_t> DataVector(Data, Data + sizeof(Data));
		std::vector<std::uint8_t> PacketVector = FindPacket(DataVector);

		bool Result = PacketVector.size() == 6;

		utils::test::RESULT("Find: packet", Result);
	}

	//Test Find: packet1 + rubbish
	{
		std::uint8_t Data[] = { 0xF9, 0xF9, 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9, 0xF9, 0x03, 0xF9 };

		std::vector<std::uint8_t> DataVector(Data, Data + sizeof(Data));
		std::vector<std::uint8_t> PacketVector = FindPacket(DataVector);

		bool Result = PacketVector.size() == 6;

		utils::test::RESULT("Find: packet + rubbish", Result);
	}

	//Test Find: packet2 F9 13 73 01 5D F9
	{
		std::uint8_t Data[] = { 0xF9, 0x13, 0x73, 0x01, 0x5D, 0xF9 };

		std::vector<std::uint8_t> DataVector(Data, Data + sizeof(Data));
		std::vector<std::uint8_t> PacketVector = FindPacket(DataVector);

		bool Result = PacketVector.size() == 6;

		utils::test::RESULT("Find: packet2", Result);
	}

	//Test Parse: F9 03 73 01 D7 F9
	{
		std::uint8_t Data[] = { 0xF9, 0x03, 0x73, 0x01, 0xD7, 0xF9 };

		std::vector<std::uint8_t> DataVector(Data, Data + sizeof(Data));

		tPacket Packet_Decoded;

		bool Result = tPacket::TryParse(DataVector, Packet_Decoded);

		utils::test::RESULT("Parse: F9 03 73 01 D7 F9", Result);
	}

	//Test Make: UIH ToVector-TryParse
	{
		std::uint8_t Data[] = {'A', 'B', 'C', '6'};

		std::vector<std::uint8_t> DataVector(Data, Data + sizeof(Data));

		tPacket Packet(tPacketFieldControlFrameType::UIH, true, 4, DataVector);

		std::vector<std::uint8_t> PacketVector = Packet.ToVector();

		tPacket Packet_Decoded;

		bool Result = tPacket::TryParse(PacketVector, Packet_Decoded);

		utils::test::RESULT("Make: UIH ToVector-TryParse", Result);
	}

	//Test Find: skip invalid ETX
	{
		// Create a valid packet
		tPacket ValidPacket(tPacketFieldControlFrameType::SABM, true, 4);
		std::vector<std::uint8_t> ValidPacketVector = ValidPacket.ToVector();

		// Create invalid packet by changing ETX to 0xFF
		std::vector<std::uint8_t> InvalidPacketVector = ValidPacketVector;
		InvalidPacketVector.back() = 0xFF;

		// Data: invalid packet + valid packet
		std::vector<std::uint8_t> DataVector;
		DataVector.insert(DataVector.end(), InvalidPacketVector.begin(), InvalidPacketVector.end());
		DataVector.insert(DataVector.end(), ValidPacketVector.begin(), ValidPacketVector.end());

		std::vector<std::uint8_t> PacketVector = FindPacket(DataVector);

		// Should skip the invalid packet (wrong ETX) and return the valid one
		bool Result = (PacketVector.size() == ValidPacketVector.size()) &&
		              (std::equal(PacketVector.begin(), PacketVector.end(), ValidPacketVector.begin()));

		utils::test::RESULT("Find: skip invalid ETX", Result);
	}

	//Test Find: skip invalid FCS
	{
		tPacket ValidPacket(tPacketFieldControlFrameType::SABM, true, 4);
		std::vector<std::uint8_t> ValidPacketVector = ValidPacket.ToVector();

		// Create invalid packet by changing FCS (byte at index 4)
		std::vector<std::uint8_t> InvalidPacketVector = ValidPacketVector;
		InvalidPacketVector[4] = 0x00;

		std::vector<std::uint8_t> DataVector;
		DataVector.insert(DataVector.end(), InvalidPacketVector.begin(), InvalidPacketVector.end());
		DataVector.insert(DataVector.end(), ValidPacketVector.begin(), ValidPacketVector.end());

		std::vector<std::uint8_t> PacketVector = FindPacket(DataVector);

		bool Result = (PacketVector.size() == ValidPacketVector.size()) &&
		              (std::equal(PacketVector.begin(), PacketVector.end(), ValidPacketVector.begin()));

		utils::test::RESULT("Find: skip invalid FCS", Result);
	}

	//Test Parse: check decoded content
	{
		std::uint8_t Data[] = {'A', 'B', 'C'};

		std::vector<std::uint8_t> DataVector(Data, Data + sizeof(Data));

		tPacket Packet(tPacketFieldControlFrameType::UIH, true, 4, DataVector);

		std::vector<std::uint8_t> PacketVector = Packet.ToVector();

		tPacket Packet_Decoded;
		bool Result = tPacket::TryParse(PacketVector, Packet_Decoded);

		if (Result)
		{
			Result &= (Packet_Decoded.GetAddress().Field.DLCI == 4);
			Result &= (Packet_Decoded.GetControl().GetFrameType() == tPacketFieldControlFrameType::UIH);
			Result &= (Packet_Decoded.GetPayload().size() == 3);
		}

		utils::test::RESULT("Parse: check decoded content", Result);
	}

	//Test Parse: check payload size
	{
		std::uint8_t Data[] = {'X', 'Y', 'Z'};

		std::vector<std::uint8_t> DataVector(Data, Data + sizeof(Data));

		tPacket Packet(tPacketFieldControlFrameType::UIH, true, 2, DataVector);

		std::vector<std::uint8_t> PacketVector = Packet.ToVector();

		tPacket Packet_Decoded;
		bool Result = tPacket::TryParse(PacketVector, Packet_Decoded);

		if (Result)
		{
			Result &= (Packet_Decoded.GetPayload().size() == 3);
		}

		utils::test::RESULT("Parse: check payload size", Result);
	}

	std::cout << '\n';
}

}
