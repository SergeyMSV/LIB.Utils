#include <utilsPacketGSMMux.h>

#include "utilsTest.h"

#include <algorithm>
#include <iostream>
#include <iomanip>

namespace utils
{

void UnitTest_PacketGSMMux()
{
	std::cout << "\n""utils::packet::gsm::cinterion::mux\n";

	using namespace utils::packet::gsm::cinterion::mux;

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
