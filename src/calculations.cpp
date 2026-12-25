#include "calculations.hpp"
#include "monte_carlo.hpp"

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <poll.h>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>

constexpr char ready_message = 'R';

static bool writeMessage(int fd, const void* data, std::size_t size)
{
    ssize_t written;

    do {
        written = write(fd, data, size);
    } while (written == -1 && errno == EINTR);

    return written == static_cast<ssize_t>(size);
}

static bool readMessage(int fd, void* data, std::size_t size)
{
    auto* bytes = static_cast<char*>(data);

    while (size > 0) {
        const auto count = read(fd, bytes, size);

        if (count == -1 && errno == EINTR) {
            continue;
        }

        if (count <= 0) {
            return false;
        }

        bytes += count;
        size -= count;
    }

    return true;
}

static bool waitForExit(pid_t pid)
{
    int status;
    pid_t waited;

    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    return waited == pid && WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS;
}

[[noreturn]] static void runChild(int write_fd, const std::vector<Circle>& circles, std::uint64_t tries, std::size_t thread_count, std::uint64_t seed)
{
    try {
        const auto on_ready = [write_fd] {
            if (!writeMessage(write_fd, &ready_message, sizeof(ready_message))) {
                throw std::runtime_error("Cannot confirm startup");
            }
        };

        const auto start  = std::chrono::steady_clock::now();
        const double area = estimateArea(circles, tries, thread_count, seed, on_ready);
        const auto finish = std::chrono::steady_clock::now();

        const std::chrono::duration<double, std::milli> elapsed = finish - start;
        const CalculationResult result{elapsed.count(), area};

        if (writeMessage(write_fd, &result, sizeof(result))) {
            _exit(EXIT_SUCCESS);
        }
    } catch (const std::exception&) {
        _exit(EXIT_FAILURE);
    }

    _exit(EXIT_FAILURE);
}

void Calculations::launch(Calculation& calculation, const std::vector<Circle>& circles, std::uint64_t tries, std::size_t thread_count, std::uint64_t seed)
{
    int channel[2];

    if (pipe(channel) == -1) {
        throw std::runtime_error("Cannot create pipe");
    }

    const pid_t pid = fork();

    if (pid == -1) {
        close(channel[0]);
        close(channel[1]);
        throw std::runtime_error("Cannot create process");
    }

    if (pid == 0) {
        close(channel[0]);

        for (const auto* other : active_) {
            if (other->read_fd_ != -1) {
                close(other->read_fd_);
            }
        }

        runChild(channel[1], circles, tries, thread_count, seed);
    }

    close(channel[1]);
    char message;

    if (!readMessage(channel[0], &message, sizeof(message)) || message != ready_message) {
        close(channel[0]);
        waitForExit(pid);
        throw std::runtime_error("Cannot start calculation");
    }

    calculation.pid_     = pid;
    calculation.read_fd_ = channel[0];
}

void Calculations::start(const std::string& name, const std::vector<Circle>& circles, std::uint64_t tries, std::size_t thread_count, std::uint64_t seed)
{
    if (!active_.empty()) {
        pollEvents(false, 0);
    }

    auto [entry, inserted] = calculations_.try_emplace(name);

    if (!inserted) {
        throw std::invalid_argument("Calculation already exists");
    }

    auto& calculation = entry->second;

    try {
        active_.push_back(&calculation);
        launch(calculation, circles, tries, thread_count, seed);
    } catch (...) {
        if (!active_.empty() && active_.back() == &calculation) {
            active_.pop_back();
        }

        calculations_.erase(entry);
        throw;
    }
}

void Calculations::collect(Calculation& calculation)
{
    CalculationResult result;

    if (waitForExit(calculation.pid_) && readMessage(calculation.read_fd_, &result, sizeof(result))) {
        calculation.result_ = result;
    }

    close(calculation.read_fd_);
    calculation.read_fd_ = -1;
    calculation.pid_     = -1;
}

bool Calculations::pollEvents(bool watch_input, int timeout)
{
    std::vector<pollfd> channels;
    channels.reserve(active_.size() + 1);

    for (const auto* calculation : active_) {
        channels.push_back({calculation->read_fd_, 0, 0});
    }

    if (watch_input) {
        channels.push_back({STDIN_FILENO, POLLIN, 0});
    }

    int count;

    do {
        count = poll(channels.data(), channels.size(), timeout);
    } while (count == -1 && errno == EINTR);

    if (count == -1) {
        throw std::runtime_error("Cannot poll input and calculations");
    }

    for (std::size_t i = active_.size(); i > 0; --i) {
        const auto index = i - 1;

        if (channels[index].revents != 0) {
            collect(*active_[index]);
            active_[index] = active_.back();
            active_.pop_back();
        }
    }

    return watch_input && channels.back().revents != 0;
}

void Calculations::waitForInput()
{
    while (!pollEvents(true, -1)) {
    }
}

void Calculations::waitAll()
{
    while (!active_.empty()) {
        pollEvents(false, -1);
    }
}

std::optional<CalculationResult> Calculations::result(const std::string& name, bool wait)
{
    auto& calculation = calculations_.at(name);

    while (calculation.pid_ != -1) {
        if (!wait) {
            pollEvents(false, 0);
            break;
        }

        pollEvents(false, -1);
    }

    if (calculation.pid_ == -1 && !calculation.result_) {
        throw std::runtime_error("Calculation failed");
    }

    return calculation.result_;
}

Calculations::~Calculations()
{
    for (auto* calculation : active_) {
        collect(*calculation);
    }
}
