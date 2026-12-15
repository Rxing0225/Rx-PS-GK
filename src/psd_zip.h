#pragma once
#include <zlib.h>
// A bounded zlib stream shared by layer channels and composite planes.
struct PsdZip {
    Bin& file;
    int64_t end;
    z_stream state{};
    array<BYTE, 16384> input{};
    bool finished = false;

    PsdZip(Bin& file, int64_t end) : file(file), end(end) {
        check(end >= file.tell() && end <= file.length, L"PSD ZIP 数据段长度无效。");
        check(inflateInit(&state) == Z_OK, L"无法初始化 PSD ZIP 解码器。");
    }
    PsdZip(const PsdZip&) = delete;
    ~PsdZip() { inflateEnd(&state); }
    void step() {
        if (!state.avail_in && file.tell() < end) {
            unsigned count = unsigned(min<int64_t>(input.size(), end - file.tell()));
            file.get(input.data(), count);
            state.next_in = input.data();
            state.avail_in = count;
        }
        auto code = inflate(&state, Z_NO_FLUSH);
        check(code == Z_OK || code == Z_STREAM_END, L"PSD ZIP 数据损坏或不完整。");
        finished = code == Z_STREAM_END;
    }
    void row(vector<BYTE>& bytes, int bits, bool predict, vector<BYTE>& scratch) {
        state.next_out = bytes.data();
        state.avail_out = unsigned(bytes.size());
        while (state.avail_out) {
            check(!finished, L"PSD ZIP 解压长度不足。");
            step();
        }
        if (!predict)
            return;
        if (bits == 16) {
            unsigned prior = 0;
            for (size_t at = 0; at < bytes.size(); at += 2) {
                prior = (prior + 256 * bytes[at] + bytes[at + 1]) & 65535;
                bytes[at] = BYTE(prior >> 8);
                bytes[at + 1] = BYTE(prior);
            }
        } else {
            for (size_t at = 1; at < bytes.size(); ++at)
                bytes[at] = BYTE(bytes[at] + bytes[at - 1]);
            if (bits == 32) {
                auto width = bytes.size() / 4;
                scratch.resize(bytes.size());
                for (size_t x = 0; x < width; ++x)
                    for (size_t channel = 0; channel < 4; ++channel)
                        scratch[x * 4 + channel] = bytes[channel * width + x];
                bytes.swap(scratch);
            }
        }
    }
    void finish(bool allowPadding = false) {
        BYTE extra;
        state.next_out = &extra;
        state.avail_out = 1;
        while (!finished) {
            step();
            check(state.avail_out == 1, L"PSD ZIP 解压长度超出声明。");
        }
        auto unused = end - file.tell() + state.avail_in;
        check(!unused || (allowPadding && unused == 1 &&
                               (state.avail_in ? *state.next_in : file.byte()) == 0),
              L"PSD ZIP 尾部数据无效。");
    }
};
