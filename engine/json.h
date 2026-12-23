// Đọc JSON vừa đủ dùng cho câu trả lời của API. Chuỗi là UTF-8.
#pragma once
#include <string>
#include <vector>

namespace json {

struct Value {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool boolean = false;
    double number = 0;
    std::string text;
    std::vector<Value> items;          // phần tử của mảng, hoặc giá trị của đối tượng
    std::vector<std::string> names;    // tên tương ứng với items khi là đối tượng
    const Value& operator[](const char* name) const;   // không có thì trả về Null
};

bool parse(const std::string& source, Value& out);   // false: không phải JSON hợp lệ
std::string quote(const std::string& utf8);          // thành chuỗi JSON, có cả dấu ngoặc kép

}  // namespace json
