#include <utilsTest.h>

namespace utils
{
	void UnitTest_PacketGSMMux();
}

int main()
{
	utils::UnitTest_PacketGSMMux();

	utils::test::RESULT_Total();

	return 0;
}
