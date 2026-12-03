#pragma once
#include <iostream>
#include <streambuf>

// Silence the witness's gameplay stdout while it runs without opening a file.
class QuietCliOutput {
    class Sink final : public std::streambuf {
        int_type overflow(int_type ch) override { return traits_type::not_eof(ch); }
        std::streamsize xsputn(const char *, std::streamsize size) override { return size; }
    };
    Sink sink;
    std::streambuf *original;
public:
    QuietCliOutput() : original(std::cout.rdbuf(&sink)) {}
    ~QuietCliOutput() { std::cout.rdbuf(original); }
    QuietCliOutput(const QuietCliOutput &) = delete;
    QuietCliOutput &operator=(const QuietCliOutput &) = delete;
};
