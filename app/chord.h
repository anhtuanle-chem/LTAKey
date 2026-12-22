// Phím tắt chỉ gồm phím bổ trợ (Ctrl+Shift, Shift+Alt...): tính khi nhả ra mà chưa bấm phím nào khác.
#pragma once

struct ChordTracker {
    // held: các phím bổ trợ khác đang giữ; self: bit của phím này, 0 nếu không phải phím bổ trợ.
    void press(unsigned held, unsigned self) { armed_ = self ? held | self : 0; }
    // Trả về tổ hợp vừa hoàn thành, 0 nếu không có
    unsigned release(unsigned self) {
        const unsigned done = self ? armed_ : 0;
        if (self) armed_ = 0;
        return done & (done - 1) ? done : 0;   // ít nhất hai phím
    }
    void cancel() { armed_ = 0; }

private:
    unsigned armed_ = 0;
};
