#include "calculations.hpp"
#include "geometry.hpp"

#include <array>
#include <cerrno>
#include <format>
#include <functional>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <unordered_map>
#include <utility>
#include <vector>

using Words = std::vector<std::string>;

static void checkSize(const Words& words, std::size_t expected)
{
    if (words.size() != expected) {
        throw std::invalid_argument("Wrong number of arguments");
    }
}

static void checkName(const std::string& name)
{
    if (!std::isalpha(name.front(), std::locale::classic())) {
        throw std::invalid_argument("Invalid name");
    }
}

template <typename Integer>
static Integer parseInteger(const std::string& token)
{
    std::istringstream input(token);
    Integer value;
    input >> value;

    if (input.fail() || !input.eof()) {
        throw std::invalid_argument("Expected an integer");
    }

    return value;
}

static void printCircle(const Circle& circle)
{
    std::cout << std::format("{} ({} {})\n", circle.radius_, circle.x_, circle.y_);
}

static void printBounds(const Rectangle& bounds)
{
    std::cout << std::format("({} {}) ({} {})\n", bounds.left_, bounds.bottom_, bounds.right_, bounds.top_);
}

class Commands
{
public:
    void run();

private:
    void executeLine(const std::string& line);
    void execute(const Words& words);
    void addCircle(const Words& words);
    void addSet(const Words& words);
    void showCircle(const Words& words);
    void showSet(const Words& words);
    void showFrame(const Words& words);
    void showSetFrame(const Words& words);
    void startCalculation(const Words& words);
    void showStatus(const Words& words);
    void waitForResult(const Words& words);
    void printResult(const Words& words, bool wait);

    std::unordered_map<std::string, Circle> circles_;
    std::unordered_map<std::string, std::vector<Circle>> sets_;
    Calculations calculations_;
};

void Commands::addCircle(const Words& words)
{
    checkSize(words, 5);
    const auto& name = words[1];
    checkName(name);

    const Circle circle{parseInteger<int>(words[2]), parseInteger<int>(words[3]), parseInteger<int>(words[4])};

    if (circle.radius_ <= 0 || circles_.contains(name)) {
        throw std::invalid_argument("Invalid circle");
    }

    circles_.emplace(name, circle);
}

void Commands::addSet(const Words& words)
{
    if (words.size() < 3) {
        throw std::invalid_argument("Missing set arguments");
    }

    const auto& name = words[1];
    checkName(name);
    const auto size = parseInteger<std::int64_t>(words[2]);

    if (size <= 0 || static_cast<std::size_t>(size) != words.size() - 3 || sets_.contains(name)) {
        throw std::invalid_argument("Invalid set");
    }

    std::vector<Circle> circles;
    circles.reserve(size);

    for (std::size_t i = 3; i < words.size(); ++i) {
        circles.push_back(circles_.at(words[i]));
    }

    sets_.emplace(name, std::move(circles));
}

void Commands::showCircle(const Words& words)
{
    checkSize(words, 2);
    printCircle(circles_.at(words[1]));
}

void Commands::showSet(const Words& words)
{
    checkSize(words, 2);

    for (const auto& circle : sets_.at(words[1])) {
        printCircle(circle);
    }
}

void Commands::showFrame(const Words& words)
{
    checkSize(words, 2);
    printBounds(boundingBox(circles_.at(words[1])));
}

void Commands::showSetFrame(const Words& words)
{
    checkSize(words, 2);
    printBounds(boundingBox(sets_.at(words[1])));
}

void Commands::startCalculation(const Words& words)
{
    checkSize(words, 6);
    const auto& name = words[1];
    checkName(name);

    const auto seed         = parseInteger<std::int64_t>(words[2]);
    const auto& circles     = sets_.at(words[3]);
    const auto thread_count = parseInteger<std::int64_t>(words[4]);
    const auto tries        = parseInteger<std::int64_t>(words[5]);

    if (seed < 0 || thread_count <= 0 || tries <= 0) {
        throw std::invalid_argument("Invalid calculation parameters");
    }

    calculations_.start(name, circles, tries, thread_count, seed);
}

void Commands::showStatus(const Words& words)
{
    printResult(words, false);
}

void Commands::waitForResult(const Words& words)
{
    printResult(words, true);
}

void Commands::printResult(const Words& words, bool wait)
{
    checkSize(words, 2);
    const auto& name  = words[1];
    const auto result = calculations_.result(name, wait);

    if (result) {
        std::cout << std::format("{} {:.3f} {:.3f}\n", name, result->milliseconds_, result->area_);
    } else {
        std::cout << std::format("{} <IN PROGRESS>\n", name);
    }
}

void Commands::execute(const Words& words)
{
    using namespace std::string_view_literals;

    static constexpr std::array handlers{
        std::pair{"circle"sv, &Commands::addCircle},
        std::pair{"set"sv, &Commands::addSet},
        std::pair{"show"sv, &Commands::showCircle},
        std::pair{"showset"sv, &Commands::showSet},
        std::pair{"frame"sv, &Commands::showFrame},
        std::pair{"frameset"sv, &Commands::showSetFrame},
        std::pair{"area-on"sv, &Commands::startCalculation},
        std::pair{"status"sv, &Commands::showStatus},
        std::pair{"wait"sv, &Commands::waitForResult},
    };

    if (words.empty()) {
        throw std::invalid_argument("Empty command");
    }

    for (const auto& [name, handle] : handlers) {
        if (name == words.front()) {
            std::invoke(handle, *this, words);
            return;
        }
    }

    std::cout << "<UNKNOWN COMMAND>\n";
}

void Commands::executeLine(const std::string& line)
{
    std::istringstream input(line);
    Words words;
    std::string word;

    while (input >> word) {
        words.push_back(word);
    }

    try {
        execute(words);
    } catch (const std::exception&) {
        std::cout << "<INVALID COMMAND>\n";
    }

    std::cout.flush();
}

void Commands::run()
{
    std::array<char, 4096> buffer;
    std::string line;

    while (true) {
        calculations_.waitForInput();
        const auto count = read(STDIN_FILENO, buffer.data(), buffer.size());

        if (count < 0 && errno == EINTR) {
            continue;
        }

        if (count < 0) {
            throw std::runtime_error("Cannot read input");
        }

        if (count == 0) {
            break;
        }

        for (char ch : std::string_view(buffer.data(), count)) {
            if (ch == '\n') {
                executeLine(line);
                line.clear();
            } else {
                line.push_back(ch);
            }
        }
    }

    if (!line.empty()) {
        executeLine(line);
    }

    calculations_.waitAll();
}

int main()
{
    try {
        Commands commands;
        commands.run();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
