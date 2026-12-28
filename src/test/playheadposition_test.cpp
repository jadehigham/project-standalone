#include "waveform/playheadposition.h"

#include <gtest/gtest.h>

using namespace mixxx::playheadposition;

TEST(PlayheadPositionTest, EveryChoiceComesBackFromWhatItStores) {
    for (int choice = 0; choice <= 2; choice++) {
        EXPECT_EQ(choice, choiceFromFraction(fractionFromChoice(choice)));
    }
}

TEST(PlayheadPositionTest, LeftAndRightAreEquallyFarFromTheEdges) {
    EXPECT_DOUBLE_EQ(0.5, fractionFromChoice(1));
    EXPECT_DOUBLE_EQ(fractionFromChoice(0), 1.0 - fractionFromChoice(2));
}

TEST(PlayheadPositionTest, OtherValuesGetTheClosestChoice) {
    EXPECT_DOUBLE_EQ(0.5, fractionFromChoice(7));
    EXPECT_DOUBLE_EQ(0.5, fractionFromChoice(-1));
    EXPECT_EQ(0, choiceFromFraction(0.0));
    EXPECT_EQ(1, choiceFromFraction(0.45));
    EXPECT_EQ(2, choiceFromFraction(1.0));
}
