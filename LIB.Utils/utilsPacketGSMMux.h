///////////////////////////////////////////////////////////////////////////////////////////////////
// utilsPacketGSMMux
// 2012-03-28 - 2019-05-11 - 2026-12-12
// C++20
// 
// Based on wm01_mux_guide_v13.pdf
// Supported modules: Cinterion BGS2R1, BGS2R2, EHS5R2
///////////////////////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <libConfig.h>

#include <vector>

#include <cstdint>

namespace utils
{
namespace packet
{
namespace gsm
{
namespace mux
{

constexpr int kContainerSize = 6; // STX + Address + Control + Length + FCS + ETX
// The maximum frame size N1 (defined in GSM 07.10) is fixed to 98 bytes and cannot be changed if the product supports Cinterion Multiplexer Protocol versions 1 - 3.
// With Cinterion Multiplexer Protocol version 4, the frame size is adjustable as described in Section 5.5.2.
// The maximum frame size is the same for sending and receiving.
// For general explanations regarding frames see also Chapter 4 in this manual and GSM 07.10.
constexpr int kContainerFrameSizeMax = 98;

union tPacketFieldAddress
{
	struct
	{
		std::uint8_t EA   : 1; // Extension bit, Always = 1
		std::uint8_t CR   : 1; // Command/Response
		std::uint8_t DLCI : 6; // Data Link Connector Identifier
	}Field;
	std::uint8_t Value;
};

enum class tPacketFieldControlFrameType : std::uint8_t
{
	SABM	= 0x2F, // Set Asynchronous Balanced Mode
	UA		= 0x63, // Unnumbered Acknowledgement
	DM		= 0x0F, // Disconnected Mode
	DISC	= 0x43, // Disconnect
	UIH		= 0xEF, // Unnumbered Information with Header check
};

union tPacketFieldControl // FrameType
{
	struct
	{
		std::uint8_t      : 4;
		std::uint8_t PF   : 1; // Poll/Final bit (For each DLCI, only one frame with P = 1 may ever be expected)
		std::uint8_t      : 3;
	}Field;
	std::uint8_t Value;

	tPacketFieldControlFrameType GetFrameType() const
	{
		return static_cast<tPacketFieldControlFrameType>(Value & 0xEF);
	}

	void SetFrameType(tPacketFieldControlFrameType frameType)
	{
		Value |= static_cast<std::uint8_t>(frameType);
	}
};

// Cinterion: As the maximum frame size N1 is 98 bytes and cannot be changed the E/A bit is always 1. (Multiplexer Protocol versions 1 - 3)
// Quectel multiplexer only supports one octet is transmitted. So EA is always set to 1; (GSM_MUX_AN_V1.00.pdf)
union tPacketFieldLength // Also length type - Length can be either 7 or 15 bit
{
	struct
	{
		std::uint8_t EA     : 1; // Extension bit: EA = 1 -> 1 octet, EA = 0 -> >2 octets length information
		std::uint8_t Length : 7; // Length or part of length...
	}Field;
	std::uint8_t Value;
};

std::vector<std::uint8_t> FindPacket(std::vector<std::uint8_t>& receivedData);

class tPacket
{
	tPacketFieldAddress m_Address;
	tPacketFieldControl m_Control;
	std::vector<std::uint8_t> m_Payload;

public:
	tPacket();
	tPacket(tPacketFieldControlFrameType frameType, bool command, std::uint8_t dlci);
	tPacket(tPacketFieldControlFrameType frameType, bool command, std::uint8_t dlci, std::vector<std::uint8_t>& payload);

	static bool TryParse(const std::vector<std::uint8_t>& packetRaw, tPacket& packet);

	tPacketFieldAddress GetAddress() const { return m_Address; }
	tPacketFieldControl GetControl() const { return m_Control; }
	std::vector<std::uint8_t> GetPayload() const { return m_Payload; }

	std::vector<std::uint8_t> ToVector();
};

// The commands are sent as information in the multiplexer control channel frame.

union tMuxControlChannel
{
	struct
	{
		std::uint8_t EA   : 1; // Always = 1
		std::uint8_t CR   : 1; // Command/Response
		std::uint8_t Type : 6;
	}Field;
	std::uint8_t Value;
};

enum tMuxControlChannelType // [TBD] -> enum class
{
	tMuxControlChannelType_CLD = 0x30,
	tMuxControlChannelType_TST = 0x08,
	tMuxControlChannelType_MSC = 0x38,
};

union tV24ControlSignals
{
	// Direction host application -> module (for request only) MUX V3:
	// RTC: mapped to DTR
	// RTR: mapped to RTS
	// Bit 5, 6, 7, 8 are not valid.

	// Direction module -> host application (for request only) MUX V3:
	// RTC: mapped to DSR
	// RTR: mapped to CTS
	// RING: mapped to RING (IC)
	// DCD: mapped to DCD (DV)
	// Bit 5, 6 are not valid

	struct
	{
		std::uint8_t EA   : 1; // Always = 1
		std::uint8_t FC   : 1; // The bit is set to 1(one) when the device is unable to accept frames.
		std::uint8_t RTC  : 1; // The bit is set to 1 when the device is ready to communicate.
		std::uint8_t RTR  : 1; // The bit is set to 1 when the device is ready to receive data.
		std::uint8_t      : 2;
		std::uint8_t RING : 1;
		std::uint8_t DCD  : 1;
	}Field;
	std::uint8_t Value;
};

union tMuxMSC // Modem Status Command
{
	struct tField
	{
		tMuxControlChannel Command;
		tPacketFieldLength Length;
		tPacketFieldAddress DLCI;
		tV24ControlSignals V24Signals;
	}Field;
	std::uint8_t Value[4];

	tMuxMSC()
	{
		Field.Command.Value = 0;
		Field.Command.Field.EA = 1;
		Field.Command.Field.CR = 1;
		Field.Command.Field.Type = tMuxControlChannelType_MSC;

		Field.Length.Field.EA = 1;
		Field.Length.Field.Length = 3;

		Field.DLCI.Value = 0;
		Field.DLCI.Field.EA = 1;
		Field.DLCI.Field.CR = 1;

		Field.V24Signals.Value = 0;
	}
};

union tMuxMSC_Break // Modem Status Command
{
	struct tField
	{
		tMuxControlChannel Command;
		tPacketFieldLength Length;
		tPacketFieldAddress DLCI;
		tV24ControlSignals V24Signals;
		std::uint8_t Break;

		//tField()
		//{
		//	Command.Value = 0;
		//	Command.Field.EA = 1;

		//	Length.Value = 0;

		//	DLCI.Value = 0;
		//	DLCI.Field.EA = 1;
		//	DLCI.Field.CR = 1;

		//	V24Signals.Value = 0;
		//}

	}Field;
	std::uint8_t Value[5];

	tMuxMSC_Break()
	{
		Field.Command.Value = 0;
		Field.Command.Field.EA = 1;
		Field.Command.Field.CR = 1;
		Field.Command.Field.Type = tMuxControlChannelType_MSC;

		Field.Length.Field.EA = 1;
		Field.Length.Field.Length = 3;

		Field.DLCI.Value = 0;
		Field.DLCI.Field.EA = 1;
		Field.DLCI.Field.CR = 1;

		Field.V24Signals.Value = 0;

		Field.Break = 0;
	}
};

}
}
}
}
