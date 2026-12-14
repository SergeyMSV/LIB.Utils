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

#include "utilsCRC.h"
#include "utilsPacket.h"

#include <optional>
#include <string>
#include <vector>

#include <cstdint>

namespace utils
{
namespace packet
{
namespace gsm_mux
{
///////////////////////////////////////////////////////////////////////////////////////////////////
//constexpr int kContainerSize = 6; // STX + Address + Control + Length + FCS + ETX

// The maximum frame size N1 (defined in GSM 07.10) is fixed to 98 bytes and cannot be changed if the product supports Cinterion Multiplexer Protocol versions 1 - 3.
// With Cinterion Multiplexer Protocol version 4, the frame size is adjustable as described in Section 5.5.2.
// The maximum frame size is the same for sending and receiving.
// For general explanations regarding frames see also Chapter 4 in this manual and GSM 07.10.
constexpr std::uint8_t kHeaderSizeMin = 3;		// Address + Control + Length
// Cinterion: As the maximum frame size N1 is 98 bytes and cannot be changed the E/A bit is always 1. (Multiplexer Protocol versions 1 - 3)
// Quectel multiplexer only supports one octet is transmitted. So EA is always set to 1; (GSM_MUX_AN_V1.00.pdf)
union tLength // Also length type - Length can be either 7 or 15 bit
{
	struct
	{
		std::uint8_t EA : 1; // Extension bit: EA = 1 -> 1 octet, EA = 0 -> >2 octets length information
		std::uint8_t Length : 7; // Length or part of length...
	}Field;
	std::uint8_t Value;
};
///////////////////////////////////////////////////////////////////////////////////////////////////
template <class TPayload, std::uint16_t kFrameSizeMax>
class tFormat
{
	enum : std::uint8_t
	{
		kContainerSTX = 0xF9,
		kContainerETX = 0xF9,
		kContainerSize = 6, // STX + Address + Control + Length + FCS + ETX
		//kHeaderSize = 3,	// Address + Control + Length
	};

	// The maximum number of characters in a sentence shall be 82, consisting of a maximum of 79 characters between the starting delimiter "$" or "!" and the terminating <CR><LF>.

	// [STX=0xF9][Address][Control][Length][Length EA=? ][Payload][Header Checksum][ETX=0xF9]

protected:
	static std::optional<TPayload> Parse(const std::vector<std::uint8_t>& a_data, std::size_t& a_bytesToRemove)
	{
		const auto posSTX = std::find(a_data.begin(), a_data.end(), kContainerSTX);
		if (posSTX == a_data.end())
		{
			a_bytesToRemove = a_data.size();
			return {};
		}
		const auto posETX = std::find(posSTX + 1, a_data.end(), kContainerETX);
		if (posETX == a_data.end()) // Whole Packet hasn't been received yet (partly received).
		{
			a_bytesToRemove = std::distance(a_data.begin(), posSTX); // + 1 stands for ETX
			return {};
		}
		const std::size_t packetSize = std::distance(posSTX, posETX) + 1;
		if (packetSize < kContainerSize)
		{
			a_bytesToRemove = std::distance(a_data.begin(), posETX) + 1; // + 1 stands for ETX
			return {};
		}
		a_bytesToRemove = std::distance(a_data.begin(), posETX) + 1; // + 1 for ETX
		std::uint8_t headerSize = kHeaderSizeMin;
		tLength length;
		length.Value = *(posSTX + 3); // + 3 stands for Length position
		if (length.Field.EA == 0)
			++headerSize;
		auto posPack = posSTX + 1;
		const std::uint8_t calcFCS = utils::crc::CRC08_GSM0710FCS(posPack, posPack + headerSize);
		const std::uint8_t rcvdFCS = *(posETX - 1);
		if (calcFCS != rcvdFCS)
			return {};
		return TPayload(posSTX + 1, posETX - 1);
	}

	static std::optional<TPayload> Parse(const std::vector<std::uint8_t>& data)
	{
		std::size_t BytesToRemove;
		return Parse(data, BytesToRemove);
	}

	static std::size_t GetSize(std::size_t payloadSize)
	{
		// payloadSize + 6: Address + Control + Length + FCS + ETX
		// +1 if payloadSize > 127: 2-octet length indicator (GSM 07.10 §5.3.1)
		return payloadSize + kContainerSize + (payloadSize > 127 ? 1 : 0);
	}

	static void Append(std::vector<std::uint8_t>& dst, const TPayload& payload)
	{
		const std::vector<std::uint8_t> content = payload.Value.ToVector();
		if (content.empty())
			return;

		dst.clear();
		dst.reserve(kContainerSize + content.size());

		dst.push_back(kContainerSTX);
		dst.insert(dst.end(), content.begin(), content.end());

		const std::uint8_t fcs = utils::crc::CRC08_GSM0710FCS(dst.begin() + 1, dst.begin() + 1 + payload.Value.GetHeaderSize());
		dst.push_back(fcs);
		dst.push_back(kContainerETX);
	}
};
///////////////////////////////////////////////////////////////////////////////////////////////////
template <class TPayload>
using tFormatGSMMux = tFormat<TPayload, 32767>;

template <class TPayload>
using tFormatGSMMuxBGS2 = tFormat<TPayload, 98>;
///////////////////////////////////////////////////////////////////////////////////////////////////
enum class tFrameType : std::uint8_t
{
	SABM	= 0x2F, // Set Asynchronous Balanced Mode
	UA		= 0x63, // Unnumbered Acknowledgement
	DM		= 0x0F, // Disconnected Mode
	DISC	= 0x43, // Disconnect
	UIH		= 0xEF, // Unnumbered Information with Header check
	//UI		= 0x03, // Unnumbered Information (not supported)
};
///////////////////////////////////////////////////////////////////////////////////////////////////
struct tContentCommon
{
	union tAddress
	{
		struct
		{
			std::uint8_t EA		: 1; // Extension bit, always = 1
			std::uint8_t CR		: 1; // Command/Response
			std::uint8_t DLCI	: 6; // Data Link Connector Identifier
		}Field;
		std::uint8_t Value;
	};

	union tControl // FrameType
	{
		struct
		{
			std::uint8_t	: 4;
			std::uint8_t PF	: 1; // Poll/Final bit (For each DLCI, only one frame with P = 1 may ever be expected)
			std::uint8_t	: 3;
		}Field;
		std::uint8_t Value;

		tFrameType GetFrameType() const
		{
			return static_cast<tFrameType>(Value & 0xEF);
		}

		void SetFrameType(tFrameType frameType)
		{
			Value |= static_cast<std::uint8_t>(frameType);
		}
	};

	tAddress Address;
	tControl Control;
	std::vector<std::uint8_t> Payload;

public:
	tContentCommon()
	{
		Address.Value = 0;
		Control.Value = 0;
	}
	tContentCommon(tFrameType frameType, bool command, std::uint8_t dlci)
	{
		Address.Value = 0;
		Address.Field.EA = 1;
		Address.Field.CR = (command ? 1 : 0);
		Address.Field.DLCI = dlci;
		Control.Value = 0;
		Control.SetFrameType(frameType);
		Control.Field.PF = 1; // For each DLCI, only one frame with P = 1 may ever be expected. (wm01_mux_guide_v13.pdf p.27)
	}
	tContentCommon(tFrameType frameType, bool command, std::uint8_t dlci, std::vector<std::uint8_t>& payload)
	{
		Address.Value = 0;
		Address.Field.EA = 1;
		Address.Field.CR = (command ? 1 : 0);
		Address.Field.DLCI = dlci;
		Control.Value = 0;
		Control.SetFrameType(frameType);
		Control.Field.PF = 1; // For each DLCI, only one frame with P = 1 may ever be expected. (wm01_mux_guide_v13.pdf p.27)
		Payload = payload;
	}

	tContentCommon(std::vector<std::uint8_t>::const_iterator cbegin, std::vector<std::uint8_t>::const_iterator cend)
	{
		const std::size_t dataSize = std::distance(cbegin, cend);
		if (dataSize < kHeaderSizeMin)
			return;
		Address.Value = *cbegin++;
		Control.Value = *cbegin++;
		tLength length;
		length.Value = *cbegin++;
		std::size_t payloadSize = length.Field.Length;
		if (length.Field.EA == 0)
		{
			if (cbegin == cend)
				return;
			std::size_t length2part = *cbegin++;
			payloadSize |= length2part << 7; // [TBD] verify it - a unit-test shall be implemented
		}
		const std::size_t headerSize = kHeaderSizeMin + (payloadSize > 127 ? 1 : 0);
		if (dataSize != headerSize + payloadSize)
			return;
		Payload = std::vector<std::uint8_t>(cbegin, cend);
	}

	bool empty() const { return size() == 0; }

public:
	std::size_t GetHeaderSize() const
	{
		return (Payload.size() > 127) ? 4 : 3; // 2-byte length if payload > 127
	}

	std::size_t size() const
	{
		return GetHeaderSize() + Payload.size();
	}

	std::size_t GetPayloadSize() const { return Payload.size(); }

	std::uint8_t operator[] (const std::size_t index) const
	{
		if (index == 0)
			return Address.Value;
		if (index == 1)
			return Control.Value;

		const std::size_t hs = GetHeaderSize();
		if (index < hs)
		{
			// Return length byte(s)
			if (hs == 3)
			{
				tLength l;
				l.Value = 0;
				l.Field.EA = 1;
				l.Field.Length = static_cast<std::uint8_t>(Payload.size());
				return l.Value;
			}
			else // hs == 4, 2-byte length
			{
				if (index == 2)
					return static_cast<std::uint8_t>(Payload.size() & 0x7F); // EA=0
				return static_cast<std::uint8_t>(Payload.size() >> 7);
			}
		}

		return Payload[index - hs];
	}

	bool operator == (const tContentCommon& val) const
	{
		return Address.Value == val.Address.Value &&
			Control.Value == val.Control.Value &&
			Payload == val.Payload;
	}
	bool operator != (const tContentCommon& val) const
	{
		return !(*this == val);
	}

	std::vector<std::uint8_t> ToVector() const
	{
		std::vector<std::uint8_t> result;
		const std::size_t payloadSize = Payload.size();
		const bool use2ByteLength = (payloadSize > 127);
		result.reserve(kHeaderSizeMin + (use2ByteLength ? 1 : 0) + payloadSize);

		result.push_back(Address.Value);
		result.push_back(Control.Value);

		if (use2ByteLength)
		{
			// GSM 07.10 §5.3.1: 2-octet length indicator
			// 1st octet: EA=0, bits 1-7 = lower 7 bits of length
			result.push_back(static_cast<std::uint8_t>(payloadSize & 0x7F) | 0x00);
			// 2nd octet: 8 bits of length
			result.push_back(static_cast<std::uint8_t>(payloadSize >> 7));
		}
		else
		{
			// 1-octet length indicator
			tLength length;
			length.Value = 0;
			length.Field.EA = 1;
			length.Field.Length = static_cast<std::uint8_t>(payloadSize);
			result.push_back(length.Value);
		}

		result.insert(result.end(), Payload.begin(), Payload.end());

		return result;
	}
};
///////////////////////////////////////////////////////////////////////////////////////////////////
struct tPayloadCommon : public packet::tPayload<tContentCommon>
{
	tPayloadCommon() = default;
	tPayloadCommon(std::vector<std::uint8_t>::const_iterator cbegin, std::vector<std::uint8_t>::const_iterator cend)
		:tPayload(cbegin, cend)
	{
	}
};

///////////////////////////////////////////////////////////////////////////////////////////////////
/*struct tPayloadString
{
	typedef std::string value_type;
	typedef value_type::const_iterator iterator;

	value_type Value{};

	tPayloadString() = default;
	explicit tPayloadString(const value_type& value) :Value(value) {}
	tPayloadString(std::vector<std::uint8_t>::const_iterator cbegin, std::vector<std::uint8_t>::const_iterator cend)
	{
		Value.insert(Value.end(), cbegin, cend);
	}

	bool empty() const { return Value.empty(); }
	std::size_t size() const { return Value.size(); }
	iterator begin() const { return Value.begin(); }
	iterator end() const { return Value.end(); }
};*/
///////////////////////////////////////////////////////////////////////////////////////////////////
using tPacketGSMMux = utils::packet::tPacket<tFormatGSMMux, tPayloadCommon>;
using tPacketGSMMuxBGS2 = utils::packet::tPacket<tFormatGSMMuxBGS2, tPayloadCommon>;
//using tPacketGSMMuxBGS2 = utils::packet::tPacket<tFormatGSMMuxBGS2, tPayloadString>;
///using tPacketNMEA_Common_NoCRC = utils::packet::tPacket<tFormatNMEANoCRC, utils::packet::nmea::tPayloadCommon>;
//using tPacketNMEA_String_CRC = utils::packet::tPacket<tFormatNMEA, utils::packet::nmea::tPayloadString>;
//using tPacketNMEA_String_NoCRC = utils::packet::tPacket<tFormatNMEANoCRC, utils::packet::nmea::tPayloadString>;

///////////////////////////////////////////////////////////////////////////////////////////////////

}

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
		std::uint8_t EA   : 1; // Extension bit, always = 1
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

enum class tMuxControlChannelType : std::uint8_t
{
	CLD = 0x30, // Multiplexer Close Down
	TST = 0x08, // Test Command
	MSC = 0x38, // Modem Status Command
};

union tMuxControlChannel
{
	struct
	{
		std::uint8_t EA    : 1; // Always = 1
		std::uint8_t CR    : 1; // Command/Response
		std::uint8_t Type  : 6; // Coding of the command type.
	}Field;
	std::uint8_t Value;	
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
		Field.Command.Field.Type = static_cast<std::uint8_t>(tMuxControlChannelType::MSC);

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
	}Field;
	std::uint8_t Value[5];

	tMuxMSC_Break()
	{
		Field.Command.Value = 0;
		Field.Command.Field.EA = 1;
		Field.Command.Field.CR = 1;
		Field.Command.Field.Type = static_cast<std::uint8_t>(tMuxControlChannelType::MSC);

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
