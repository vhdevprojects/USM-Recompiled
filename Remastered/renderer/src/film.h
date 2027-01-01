#pragma once
#include <string>
struct Film { struct I; I* i; Film(const std::string& file, int w, int h, int fps, int kbit); void add(const unsigned char* rgba); void close(); };
