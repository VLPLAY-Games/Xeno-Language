#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cctype>
#include <string>
#include <sstream>
#include <iomanip>
#include <type_traits>
#include <functional>
#ifdef XENO_HOST_REAL_CLOCK
#include <chrono>
#include <thread>
#endif
using std::min;
using std::max;
class String {
    std::string value;
 public:
    String() = default;
    String(const char* s): value(s ? s : "") {}
    String(const std::string& s): value(s) {}
    String(char c): value(1, c) {}
    template<class T, typename std::enable_if<std::is_arithmetic<T>::value, int>::type = 0>
    String(T n): value(std::to_string(n)) {}
    String(float n, int digits) { std::ostringstream s; s << std::fixed << std::setprecision(digits) << n; value = s.str(); }
    size_t length() const { return value.size(); }
    bool isEmpty() const { return value.empty(); }
    const char* c_str() const { return value.c_str(); }
    void reserve(size_t n) { value.reserve(n); }
    char operator[](size_t i) const { return value[i]; }
    char& operator[](size_t i) { return value[i]; }
    String substring(size_t a, size_t b = std::string::npos) const { if (b < a) std::swap(a,b); return a >= value.size() ? String() : String(value.substr(a,b == std::string::npos ? b : b-a)); }
    int indexOf(const String& s, size_t start=0) const { auto p=value.find(s.value,start); return p==std::string::npos ? -1 : static_cast<int>(p); }
    int indexOf(char c, size_t start=0) const { return indexOf(String(c),start); }
    int lastIndexOf(char c) const { auto p=value.rfind(c); return p==std::string::npos ? -1 : static_cast<int>(p); }
    bool startsWith(const String& s) const { return value.compare(0,s.length(),s.value)==0; }
    bool endsWith(const String& s) const { return value.size()>=s.length() && value.compare(value.size()-s.length(),s.length(),s.value)==0; }
    void trim() { auto a=value.find_first_not_of(" \t\r\n"); auto b=value.find_last_not_of(" \t\r\n"); value = a==std::string::npos ? "" : value.substr(a,b-a+1); }
    void toLowerCase() { for (char& c:value) c=std::tolower(static_cast<unsigned char>(c)); }
    long toInt() const { return std::strtol(c_str(),nullptr,10); }
    float toFloat() const { return std::strtof(c_str(),nullptr); }
    int compareTo(const String& s) const { return value.compare(s.value); }
    String& operator+=(const String& s) { value+=s.value; return *this; }
    friend String operator+(const String& a,const String& b) { return a.value+b.value; }
    friend bool operator==(const String& a,const String& b) { return a.value==b.value; }
    friend bool operator!=(const String& a,const String& b) { return !(a==b); }
    friend bool operator<(const String& a,const String& b) { return a.value<b.value; }
};
struct HostSerial {
    std::string output;
    bool capture = true;
    std::function<void(const String&)> writer;
    std::function<int()> available_callback, read_callback;
    std::string input;
    size_t input_pos = 0;
    template<class T> void print(T v) { print(String(v)); }
    void print(const String& v) { if(capture) output.append(v.c_str(),v.length()); if(writer) writer(v); }
    void print(float v,int digits) { print(String(v,digits)); }
    template<class T> void println(T v) { print(v); print("\n"); }
    void println(float v,int digits) { print(v,digits); print("\n"); }
    void println() { print("\n"); }
    int available() { return available_callback ? available_callback() : input.size() - input_pos; }
    int peek() { return input_pos<input.size()?static_cast<unsigned char>(input[input_pos]):-1; }
    int read() { return read_callback ? read_callback() : (available() ? static_cast<unsigned char>(input[input_pos++]) : -1); }
    String readString() { return ""; }
};
extern HostSerial Serial;
constexpr int RISING=1, FALLING=2, CHANGE=3;
constexpr int INPUT=1, OUTPUT=3, INPUT_PULLUP=5, INPUT_PULLDOWN=9, HIGH=1, LOW=0;
inline void pinMode(int,int) {}
inline void digitalWrite(int,int) {}
inline int digitalRead(int) { return 0; }
inline int analogRead(int) { return 0; }
inline void analogWrite(int,int) {}
#ifdef XENO_HOST_REAL_CLOCK
inline void delay(unsigned long ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline unsigned long micros() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline unsigned long millis() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#else
inline void delay(unsigned long) {}
inline unsigned long micros() { static unsigned long now=0; return now+=10; }
inline unsigned long millis() { static unsigned long now=0; return now+=100; }

#endif
