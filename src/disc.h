#pragma once
#include <cstdint>
#include <string>
#include <vector>

bool disc_open(const std::string &cue);
size_t disc_track_count();
bool disc_read_raw(uint32_t lba, uint8_t out[2352]);
bool disc_read_user(uint32_t lba, uint8_t out[2048]);
bool disc_find(const std::string &path, uint32_t &lba, uint32_t &size);
bool disc_read_file(const std::string &path, std::vector<uint8_t> &out);
uint32_t disc_track_start(size_t k);
