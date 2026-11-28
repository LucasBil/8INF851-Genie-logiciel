#include "io/UserOutputController.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <chrono>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

TEST(UserOutputControllerTest, PrintsTraceAndFindsTheLowestCostConfiguration) {
    mss::Configuration firstConfiguration;
    firstConfiguration.set(mss::OperationName::Split, 5);
    firstConfiguration.set(mss::OperationName::Add, 10);
    mss::Configuration secondConfiguration;
    secondConfiguration.set(mss::OperationName::Split, 2);
    secondConfiguration.set(mss::OperationName::Add, 3);

    std::istringstream input("n");
    std::ostringstream output;
    mss::UserOutputController controller({firstConfiguration, secondConfiguration}, input, output);
    controller.printTrace({mss::OperationName::Split, mss::OperationName::Add});

    EXPECT_NE(output.str().find("1. Split (RAM)"), std::string::npos);
    EXPECT_NE(output.str().find("2. Add (CPU)"), std::string::npos);
    EXPECT_NE(output.str().find("Configuration 1 : 15"), std::string::npos);
    EXPECT_NE(output.str().find("Sous-total RAM : 5"), std::string::npos);
    EXPECT_NE(output.str().find("Sous-total CPU : 10"), std::string::npos);
    EXPECT_NE(output.str().find("Configuration 2 : 5"), std::string::npos);
    EXPECT_NE(output.str().find("Sous-total RAM : 2"), std::string::npos);
    EXPECT_NE(output.str().find("Sous-total CPU : 3"), std::string::npos);
    EXPECT_NE(output.str().find("Meilleure configuration : 2 (cout : 5)"),
              std::string::npos);
}

TEST(UserOutputControllerTest, ExcludesLookFromPrintedAndSavedReports) {
    mss::Configuration firstConfiguration;
    firstConfiguration.set(mss::OperationName::Split, 2);
    firstConfiguration.set(mss::OperationName::Add, 3);
    firstConfiguration.set(mss::OperationName::Look, 100);
    mss::Configuration secondConfiguration;
    secondConfiguration.set(mss::OperationName::Split, 4);
    secondConfiguration.set(mss::OperationName::Add, 3);

    std::istringstream input;
    std::ostringstream output;
    mss::UserOutputController controller({firstConfiguration, secondConfiguration}, input, output);
    const std::vector<mss::OperationName> trace = {
        mss::OperationName::Look, mss::OperationName::Split, mss::OperationName::Look,
        mss::OperationName::Add, mss::OperationName::Look};
    controller.printTrace(trace, false);
    const std::string printed = output.str();

    EXPECT_EQ(printed.find("Look"), std::string::npos);
    EXPECT_NE(printed.find("1. Split (RAM)"), std::string::npos);
    EXPECT_NE(printed.find("2. Add (CPU)"), std::string::npos);
    EXPECT_NE(printed.find("  1. Split : 2 (RAM)"), std::string::npos);
    EXPECT_NE(printed.find("  2. Add : 3 (CPU)"), std::string::npos);
    EXPECT_NE(printed.find("Configuration 1 : 5"), std::string::npos);
    EXPECT_NE(printed.find("Sous-total RAM : 2"), std::string::npos);
    EXPECT_NE(printed.find("Sous-total CPU : 3"), std::string::npos);
    EXPECT_NE(printed.find("Configuration 2 : 7"), std::string::npos);
    EXPECT_NE(printed.find("Meilleure configuration : 1 (cout : 5)"), std::string::npos);

    const auto uniqueId = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto filePath = std::filesystem::temp_directory_path() /
        ("mss_user_output_controller_no_look_" + std::to_string(uniqueId) + ".txt");
    controller.outputTrace(trace, filePath);
    std::ifstream savedFile(filePath);
    const std::string contents((std::istreambuf_iterator<char>(savedFile)),
                               std::istreambuf_iterator<char>());
    savedFile.close();
    std::filesystem::remove(filePath);
    EXPECT_EQ(contents, printed);
}

TEST(UserOutputControllerTest, ReportsZeroCostForLookOnly) {
    mss::Configuration configuration;
    std::istringstream input;
    std::ostringstream output;
    mss::UserOutputController controller({configuration}, input, output);

    controller.printTrace({mss::OperationName::Look}, false);

    EXPECT_EQ(output.str().find("Look"), std::string::npos);
    EXPECT_NE(output.str().find("Configuration 1 : 0"), std::string::npos);
    EXPECT_NE(output.str().find("Sous-total RAM : 0"), std::string::npos);
    EXPECT_NE(output.str().find("Meilleure configuration : 1 (cout : 0)"), std::string::npos);
}

TEST(UserOutputControllerTest, SavesTraceWhenTheUserAccepts) {
    mss::Configuration configuration;
    configuration.set(mss::OperationName::Rotate, 1);
    const auto uniqueId = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path filePath = std::filesystem::temp_directory_path() /
        ("mss_user_output_controller_trace_" + std::to_string(uniqueId) + ".txt");

    std::istringstream input("oui " + filePath.string());
    std::ostringstream output;
    mss::UserOutputController controller({configuration}, input, output);
    controller.printTrace({mss::OperationName::Rotate});

    std::ifstream savedFile(filePath);
    const std::string contents((std::istreambuf_iterator<char>(savedFile)),
                               std::istreambuf_iterator<char>());
    savedFile.close();
    std::filesystem::remove(filePath);

    EXPECT_NE(contents.find("1. Rotate"), std::string::npos);
    EXPECT_NE(output.str().find("Trace sauvegardee."), std::string::npos);
}

TEST(UserOutputControllerTest, RejectsPrintingWithoutAnActiveConfiguration) {
    std::istringstream input("n");
    std::ostringstream output;
    mss::UserOutputController emptyController({}, input, output);
    EXPECT_THROW(emptyController.printTrace({}, false), std::logic_error);

    mss::Configuration configuration;
    mss::UserOutputController controller({configuration}, input, output);
    EXPECT_THROW(controller.printTrace({mss::OperationName::Rotate}), std::out_of_range);
}

TEST(UserOutputControllerTest, RejectsInvalidSaveChoiceAndUnavailableInput) {
    mss::Configuration configuration;
    configuration.set(mss::OperationName::Rotate, 1);

    std::istringstream invalidChoice("maybe n");
    std::ostringstream firstOutput;
    mss::UserOutputController firstController({configuration}, invalidChoice, firstOutput);
    EXPECT_NO_THROW(firstController.printTrace({mss::OperationName::Rotate}));
    EXPECT_NE(firstOutput.str().find("Repondez par oui ou non."), std::string::npos);

    std::istringstream unavailableInput;
    std::ostringstream secondOutput;
    mss::UserOutputController secondController({configuration}, unavailableInput, secondOutput);
    EXPECT_THROW(secondController.printTrace({mss::OperationName::Rotate}), std::runtime_error);
}

TEST(UserOutputControllerTest, RejectsInvalidOperationsAndFailedTraceFiles) {
    mss::Configuration configuration;
    configuration.set(static_cast<mss::OperationName>(99), 1);
    std::istringstream input;
    std::ostringstream output;
    mss::UserOutputController controller({configuration}, input, output);
    EXPECT_THROW(controller.printTrace({static_cast<mss::OperationName>(99)}, false),
                 std::logic_error);

    const auto uniqueId = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto missingPath = std::filesystem::temp_directory_path() /
        ("mss_missing_directory_" + std::to_string(uniqueId)) / "trace.txt";
    std::istringstream saveInput(missingPath.string());
    std::ostringstream saveOutput;
    mss::UserOutputController saveController({configuration}, saveInput, saveOutput);
    EXPECT_THROW(saveController.outputTrace({mss::OperationName::Rotate}), std::runtime_error);
}
