#include <gtest/gtest.h>
#include <resultset.h>
#include <string.h>
#include <string>

using namespace std;

int main(int argc, char **argv) {
	testing::GTEST_FLAG(repeat) = 50;
	testing::GTEST_FLAG(shuffle) = true;
	testing::GTEST_FLAG(death_test_style) = "threadsafe";

	// Preserve the defaults while allowing bounded command-line regression runs.
	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
