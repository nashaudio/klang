#define KLANG_CONTROL_REFERENCES 1
#ifdef abs
#undef abs
#endif
#ifdef sqrt
#undef sqrt
#endif
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#ifdef clamp
#undef clamp
#endif

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>
#include <stdlib.h>
#include <cmath>
#if defined(__WAJIC__) && !defined(_LIBCPP_HAS_NO_LOCALIZATION)
#pragma push_macro("_LIBCPP_HAS_NO_LOCALIZATION")
#define _LIBCPP_HAS_NO_LOCALIZATION
#include <complex>
#pragma pop_macro("_LIBCPP_HAS_NO_LOCALIZATION")
#else
#include <complex>
#endif
#include <math.h>
#include <limits>
#include <assert.h>
#include <array>
#include <memory>
#include <optional>
#include <vector>
#include <string>
#include <cstdarg>
#include <cstring>
#include <climits>
#include <thread>
#include <algorithm>
#include <type_traits>
#include <mutex>
#include <functional>
#include <float.h>
#include <utility>
#include <chrono>
#include <cstdint>
#include <stdexcept>

#define HAS_KLANG 1

// Set to 1 before including Klang to restore compiler warnings suppressed for
// compatibility with the supported host/plugin builds.
#ifndef KLANG_STRICT
#define KLANG_STRICT 0
#endif

#if defined(_MSC_VER) && !KLANG_STRICT
#pragma warning(push)
#pragma warning(disable: 4587 4263 4264 4996)
#define KLANG_WARNING_SCOPE 1
#endif

// Studio wrappers define KLANG in both Release and Debug builds.
// Other hosts may opt in explicitly; use one setting throughout a module.
#ifndef HAS_KLANG_DEBUG
#if defined(KLANG) && KLANG
#define HAS_KLANG_DEBUG 1
#else
#define HAS_KLANG_DEBUG 0
#endif
#endif

#pragma once

#ifdef __wasm__
#define THREAD_LOCAL
static inline float _sqrt(float x) { return __builtin_sqrtf(x); }
static inline float _abs(float x) { return __builtin_fabsf(x); }
#define SQRT _sqrt
#define SQRTF _sqrt
#define ABS _abs
#define FABS _abs

#elif defined(__APPLE__)
#define THREAD_LOCAL
#define SQRT ::sqrt
#define SQRTF ::sqrtf
#define ABS ::abs
#define FABS ::fabsf

#elif defined(_MSC_VER)
#define THREAD_LOCAL thread_local
#define SQRT ::sqrt
#define SQRTF ::sqrtf
#define ABS ::abs
#define FABS ::fabsf

#else
#define THREAD_LOCAL thread_local
#define SQRT ::sqrt
#define SQRTF ::sqrtf
#define ABS ::abs
#define FABS ::fabsf
#endif

#if defined(DEBUG) || defined(_DEBUG)
#define KLANG_DEBUG 1
#else
#define KLANG_DEBUG 0
#endif

#ifndef GRAPH_SIZE
#define GRAPH_SIZE 44100
#endif

#define GRAPH_SERIES 4

#define IS_SIMPLE_TYPE(type)																					\
	static_assert(!std::is_polymorphic_v<type>, "signal has virtual table");									\
	static_assert(!std::has_virtual_destructor_v<type>, "signal has virtual destructor");						\
	static_assert(std::is_trivially_copyable_v<type>, "signal is not trivially copyable");						\
	static_assert(std::is_trivially_copy_assignable_v<type>, "signal is not trivially copy assignable");		\
	static_assert(std::is_trivially_copy_constructible_v<type>, "signal is not trivially copy assignable");		\
	static_assert(std::is_trivially_destructible_v<type>, "signal is not trivially copy assignable");			\
	static_assert(std::is_trivially_move_assignable_v<type>, "signal is not trivially copy assignable");		\
	static_assert(std::is_trivially_move_constructible_v<type>, "signal is not trivially copy assignable");

namespace klang {
	typedef unsigned char byte;

	/// Klang language version (major.minor.build.debug)
	struct Version {
		unsigned char major, minor, build, extra;
		bool isDebug() const { return extra & 1; }
		bool atLeast(unsigned char M, unsigned char m, unsigned char b) const {
			return M < major || (M == major && m < minor) || (M == major && m == minor && b <= build);
		}
		bool below(unsigned char M, unsigned char m, unsigned char b) const { return !atLeast(M, m, b); }
	}
	static constexpr version = { 0, 7, 16, KLANG_DEBUG };

	/// Klang mode identifiers (e.g. averages, level following)
	enum Mode { Peak, RMS, Mean };

#define DENORMALISE 1.175494e-38f

	/// Constant scalar (pre-converted to double, float and int).
	struct constant {

		/// Create a constant from the given value.
		constexpr constant(double value) noexcept
			: d(value), f(static_cast<float>(value)), i(static_cast<int>(value)), inv(value == 0.0f ? 0.0f : static_cast<float>(1.0 / value)) {
		}

		const double d; //!< Constant as double
		const float f; //!< Constant as float
		const int i; //!< Constant as integer
		const float inv; //!< Inverse of constant

		constexpr operator float() const noexcept { return f; }

		/// Constant raised to the power, x.
		float operator^(float x) const { return std::pow(f, x); }
		float operator^(int x) const { return static_cast<float>(std::pow(d, x)); }
		float operator^(double x) const { return static_cast<float>(std::pow(d, x)); }
	};

#define CONSTANT constexpr constant

#if __cplusplus == 201703L
	/// @internal
	template <typename T>
	inline constexpr bool is_literal = std::is_literal_type_v<T>;
#else
	/// @internal
	template <typename T>
	inline constexpr bool is_literal = std::is_trivially_constructible_v<T> && std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>;
#endif
	/// @internal
	template<typename Base, typename Derived>
	constexpr bool is_derived_from() {
		return std::is_base_of_v<Base, Derived>;
	}
	/// @internal
	template<typename Head, typename... Tail>
	constexpr bool are_scalars(Head&& head, Tail&&... tail) {
		using T = std::decay_t<decltype(head)>;
		return std::is_scalar_v<T> && ((sizeof... (Tail)) == 0 || are_scalars(std::forward<decltype(tail)>(tail)...));
	}
	/// @internal
	template <typename BASE, int EXP>
	inline constexpr BASE poweri(BASE base) {
		BASE result = 1;
		constexpr bool negative = EXP < 0;
		int exp = negative ? -EXP : EXP;
		while (exp > 0) {
			if (exp % 2 == 1)
				result *= base;
			base *= base;
			exp >>= 1;
		}
		return negative ? 1 / result : result;
	}
	/// @internal
	template <typename BASE, typename EXP>
	using power_t = typename std::conditional_t<std::is_integral_v<BASE>, float, BASE>;

	/// Raise @a base to the power @a exp.
	template <typename BASE, typename EXP, std::enable_if_t < is_literal<EXP>, bool>>
	inline constexpr power_t<BASE, EXP> power(BASE base, EXP exp) {
		if constexpr (std::is_integral_v<EXP>) {
			switch (exp) {
			case 0:  return (BASE)1;
			case 1:  return base;
			case 2:  return base * base;
			case 3:  return base * base * base;
			case 4:  return base * base * base * base;
			case -1: return (BASE)1 / base;
			case -2: return (BASE)1 / (base * base);
			case -3: return (BASE)1 / (base * base * base);
			case -4: return (BASE)1 / (base * base * base * base);
			default:
				return poweri<BASE, exp>(base);
			}
		}
		else if constexpr (std::is_floating_point_v<EXP>) {
			if constexpr (exp == (EXP)0)	   return 1;
			else if constexpr (exp == (EXP)1)  return base;
			else if constexpr (exp == (EXP)2)  return base * base;
			else if constexpr (exp == (EXP)3)  return base * base * base;
			else if constexpr (exp == (EXP)4)  return base * base * base * base;
			else if constexpr (exp == (EXP)-1) return 1 / base;
			else if constexpr (exp == (EXP)-2) return 1 / (base * base);
			else if constexpr (exp == (EXP)-3) return 1 / (base * base * base);
			else if constexpr (exp == (EXP)-4) return 1 / (base * base * base * base);
		}
		return (BASE)std::pow(base, exp);;
	}

	/// Raise @a base to the power @a exp.
	template <typename BASE, typename EXP>
	inline constexpr power_t<BASE, EXP> power(BASE base, EXP exp) {
		if constexpr (std::is_integral_v<BASE>) {
			return power(float(base), exp);
		}
		else if constexpr (std::is_integral_v<EXP>) {
			switch (exp) {
			case 0:  return (BASE)1;
			case 1:  return base;
			case 2:  return base * base;
			case 3:  return base * base * base;
			case 4:  return base * base * base * base;
			case -1: return (BASE)1 / base;
			case -2: return (BASE)1 / (base * base);
			case -3: return (BASE)1 / (base * base * base);
			case -4: return (BASE)1 / (base * base * base * base);
			}
		}
		else if constexpr (std::is_floating_point_v<EXP>) {
			if (base == (BASE)10)	 return (power_t<BASE, EXP>)::exp(exp * (EXP)2.3025850929940456840179914546843642076011014886287729760333279009);
			else if (exp == (EXP)0)	 return (power_t<BASE, EXP>)1;
			else if (exp == (EXP)1)  return base;
			else if (exp == (EXP)2)  return base * base;
			else if (exp == (EXP)3)  return base * base * base;
			else if (exp == (EXP)4)  return base * base * base * base;
			else if (exp == (EXP)-1) return (power_t<BASE, EXP>)1 / base;
			else if (exp == (EXP)-2) return (power_t<BASE, EXP>)1 / (base * base);
			else if (exp == (EXP)-3) return (power_t<BASE, EXP>)1 / (base * base * base);
			else if (exp == (EXP)-4) return (power_t<BASE, EXP>)1 / (base * base * base * base);
		}
		return power_t<BASE, EXP>(std::pow(base, exp));
	}

	/// Return the minimum of two values.
	using std::min;

	/// Return the maximum of two values.
	using std::max;

	/// The mathematical constant, pi (and it's inverse).
	constexpr constant pi = { 3.1415926535897932384626433832795 };

	/// The natural logorithm of 2 (and it's inverse).
	constexpr constant ln2 = { 0.6931471805599453094172321214581 };

	/// The square root of 2 (and it's inverse).
	constexpr constant root2 = { 1.4142135623730950488016887242097 };

	/// Generates a random number between min and max. Use an integer types for whole numbers.
	template<typename TYPE>
	inline static TYPE random(const TYPE min, const TYPE max) { return rand() * ((max - min) / (TYPE)RAND_MAX) + min; }

	/// Set the random seed (to allow repeatable random generation).
	inline static void random(const unsigned int seed) { srand(seed); }

	/// A function that handles an event.
	typedef void event;

	/// Variable-sized array, pre-allocated to a max. capacity.
	template<typename TYPE, int CAPACITY>
	struct Array {
		unsigned int count = 0;
		TYPE items[CAPACITY];

		/// The maximum capacity of the array.
		static int capacity() { return CAPACITY; }

		/// The current number of items in the array.
		unsigned int size() const { return count; }

		/// Add the specified item to the end of the array.
		void add(const TYPE& item) {
			if (count < CAPACITY)
				items[count++] = item;
		}

		/// Add a blank item to the end of the array, returning a pointer that allows the item to be modified.
		TYPE* add() {
			if (count < CAPACITY)
				return &items[count++];
			return nullptr;
		}

		/// Clear the array contents. Only resets the item count, without wiping memory.
		void clear() { count = 0; }

		/// Find the maximum value in the array.
		float max() const {
			float max = 0.f;
			for (unsigned int i = 0; i < count; i++)
				if (abs(items[i]) > max)
					max = items[i];
			return max;
		}

		/// Find the mean average of values in the array.
		float mean() const {
			float sum = 0.f;
			for (unsigned int i = 0; i < count; i++)
				sum += abs(items[i]);
			return sum / count;
		}

		/// Find the root mean squared (RMS) average of values in the array.
		float rms() const {
			float sum = 0.f;
			for (unsigned int i = 0; i < count; i++)
				sum += items[i] * items[i];
			return sqrt(sum / count);
		}

		/// Normalises values in the array to the specified @a target, based on peak, mean, or RMS value;
		void normalise(float target = 1.f, int mode = Peak) {
			if (!count) return;

			const float current = (mode == Peak) ? max() : (mode == Mean) ? mean() : rms();
			const float scale = current == 0.f ? 0.f : target / current;
			for (int i = 0; i < count; i++)
				items[i] *= scale;
		}

		/// Returns a reference to the array item at the given index.
		TYPE& operator[](int index) { return items[index]; }

		/// Returns a read-only reference to the array item at the given index.
		const TYPE& operator[](int index) const { return items[index]; }

		/// Construct an array given the specified values.
		Array(std::initializer_list<TYPE> init_list) {
			count = std::min(static_cast<unsigned int>(init_list.size()), static_cast<unsigned int>(CAPACITY));
			std::copy_n(init_list.begin(), count, items);
		}

		/// Construct an empty array.
		Array() = default; // Default constructor to allow empty initialization
	};

	struct Memory
	{
		typedef unsigned char Byte;
		typedef Byte* Pointer;

		Pointer start, ptr, end;
		size_t size;
		bool owned;

		Memory() {
			detach();
		}

		Memory(size_t size) {
			create(size);
		}

		~Memory() {
			free();
		}

		// attach to an existing buffer
		void attach(unsigned char* data, size_t size, bool own = false) {
			Memory::size = size;
			start = ptr = data;
			end = start + size;
			owned = own;
		}

		// detach from the buffer (without freeing it)
		void detach() {
			start = ptr = end = nullptr;
			size = 0;
			owned = false;
		}

		// allocate memory
		bool create(size_t size) {
			free();
			start = ptr = new Byte[size];
			if (start) {
				Memory::size = size;
				end = start + size;
				owned = true;
				return true;
			}
			return false;
		}

		// clear memory
		void clear() {
			memset(start, 0, size);
		}

		// rewind memory to start
		void rewind() {
			ptr = start;
		}

		// rewind memory
		void rewind(int bytes) {
			ptr -= bytes;
		}

		// skip / fastforward memory
		void skip(int bytes) {
			ptr += bytes;
		}

		// release memory
		void free() {
			if (owned && start) {
				ptr = end = nullptr;
				delete[] start;
				start = nullptr;
				size = 0;
			}
		}

		// check if pointer is at end of memory
		bool finished() const {
			return ptr >= end;
		}

		// return memory-mapped file pointer
		FILE* file() {
			FILE* f = fopen("/dev/null", "wt");
			if (!f) f = fopen("nul", "wt");
			setvbuf(f, (char*)start, _IOFBF, size);
			return f;
		}

		bool load(const char* path) {
			FILE* f = fopen(path, "rb");
			if (!f) return false;

			// find out length of file
			fseek(f, 0, SEEK_END);
			size_t length = ftell(f);
			fseek(f, 0, SEEK_SET);

			// allocate memory and read file
			if (!create(length)) {
				fclose(f);
				return false;
			}
			fread(start, 1, length, f);
			fclose(f);

			return true;
		}

		// retrieve the next value from memory
		template<typename TYPE>
		bool get(TYPE& value) {
			if (ptr + sizeof(TYPE) > end) {
				ptr = end;
				return false;
			}
			value = *(TYPE*)ptr;
			ptr += sizeof(TYPE);
			return true;
		}

		// retrieve the next value from memory
		template<typename TYPE>
		operator TYPE() {
			TYPE value;
			get(value);
			return value;
		}

		// add a value to the memory
		template<typename TYPE>
		bool add(const TYPE& value) {
			if (ptr + sizeof(TYPE) > end)
				return false;
			*(TYPE*)ptr = value;
			ptr += sizeof(TYPE);
			return true;
		}

		// add a value to the memory
		template<typename TYPE>
		Memory& operator+=(const TYPE& value) {
			add(value);
			return *this;
		}

		// check if memory is equal to a value
		template<typename TYPE>
		bool operator==(const TYPE& value) const {
			if (ptr + sizeof(TYPE) > end)
				return false;
			return value == *(TYPE*)ptr;
		}

		// copy memory from another memory object (with resize)
		Memory& operator=(const Memory& memory) {
			if (ptr + memory.size > end)
				return *this;
			create(memory.size);
			memcpy(start, memory.start, memory.size);
			return *this;
		}

		// attach memory to another memory object
		Memory& operator=(Memory* memory) {
			free();
			attach(memory->start, memory->size);
			return *this;
		}

		// add memory data from another memory object
		Memory& operator+=(const Memory& memory) {
			if (ptr + memory.size > end)
				return *this;
			memcpy(ptr, memory.start, memory.size);
			ptr += memory.size;
			return *this;
		}

		//operator int() {
		//	if (ptr + sizeof(int) > end) {
		//		ptr = end;
		//		return 0;
		//	}
		//	ptr += sizeof(int);
		//	return *(int*)(ptr - sizeof(int));
		//}

		//operator float() {
		//	if (ptr + sizeof(float) > end) {
		//		ptr = end;
		//		return 0;
		//	}
		//	ptr += sizeof(float);
		//	return *(float*)(ptr - sizeof(float));
		//}

	//	int geti1() {
	//		if ((++_ptr) > _end) {
	//			if (_ptr == _end)
	//				return (*(BYTE*)(_ptr - 1));
	//			_ptr = _end;
	//			return 0;
	//		}
	//		return (*(int*)(_ptr - 1)) & 0xFF;
	//	}

	//	int geti2() {
	//		if ((_ptr += 2) >/*=*/ _end) {
	//			//            if(_ptr == _end)
	//			//                return (*(short*)(_ptr - 2));
	//			_ptr = _end;
	//			return 0;
	//		}
	//		return (*(int*)(_ptr - 2)) & 0xFFFF;
	//	}

	//	//	int geti3() {
	//	//		if ((_ptr += 3) > _end) {
	//	//			_ptr = _end;
	//	//			return 0;
	//	//		}
	//	//		return (*(int*)(_ptr - 3)) & 0xFFFFFF;
	//	//	}

	//	int geti4() {
	//		if ((_ptr += 4) > _end) {
	//			_ptr = _end;
	//			return 0;
	//		}
	//		return (*(int*)(_ptr - 4)) & 0xFFFFFFFF;
	//	}

	//	int geti(const int size) {
	//		switch (size) {
	//		case 1: return geti1();
	//		case 2: return geti2();
	//			//		case 3: return geti3();
	//		case 4: return geti4();
	//		default:
	//			int number = getc();
	//			for (int i = 1; i < size; i++)           // (collate bytes into multi-byte integer)
	//				number += (1 << (i * 8)) * getc();  // pow(256.0,  i) * getc();		//
	//			return number;							// (return results)
	//		}
	//	}

	//	int getbe(int size) {
	//		int number = getc();
	//		while (--size) {
	//			number <<= 8;
	//			number += getc();
	//		}
	//		return number;
	//	}

	//	bool putc(char c) {
	//		if (_ptr < _end) {
	//			*_ptr++ = c;
	//			return true;
	//		}
	//		return false;
	//	}

	//	size_t write(const void* src, const size_t size, const size_t count) {
	//		if ((_ptr + size * count) <= _end) {
	//			memcpy(_ptr, src, size * count);
	//			_ptr += size * count;
	//			return size;
	//		}
	//		else {
	//			_ptr = _end;
	//		}
	//		return 0;
	//	}

	//	/*int getshort(){
	//		_ptr+=sizeof(short);
	//		if(_ptr > _end){
	//			_ptr = _end;
	//			return 0;
	//		}
	//		return *(int*)(_ptr-sizeof(short));
	//	}

	//	int getint(){
	//		_ptr+=sizeof(int);
	//		if(_ptr > _end){
	//			_ptr = _end;
	//			return 0;
	//		}
	//		return *(int*)(_ptr-sizeof(int));
	//	}*/

	//	bool eof() const {
	//		return _ptr >= _end;
	//	}

	//	int getvari(void)
	//	{
	//		int    value;
	//		short	c;

	//		if ((value = getc()) & 0x80) {
	//			value &= 0x7f;
	//			do {
	//				value = (value << 7) + ((c = getc()) & 0x7f);
	//			} while (c & 0x80);
	//		}
	//		return value;
	//	}

	//	char* gets(int length) {
	//		if ((_ptr + length) >= _end) {
	//			_ptr = _end;
	//			_string[0] = 0;
	//		}
	//		else {
	//			memcpy(_string, _ptr, MIN(length, 255));
	//			_string[MIN(length, 255)] = 0;
	//			_ptr += length;
	//		}
	//		return _string;
	//	}

	//	char* gets0(int length) {
	//		if ((_ptr + length) >= _end) {
	//			_ptr = _end;
	//			_string[0] = 0;
	//		}
	//		else {
	//			memcpy(_string, _ptr, MIN(length, 255));
	//			_string[MIN(length, 255)] = 0;
	//			if (!_string[0])
	//				_string[0] = ' ';
	//			_ptr += length;
	//		}
	//		return _string;
	//	}

	//	char* gets_any(const char* const of) {
	//		_string[0] = 0;

	//		int length = 0;
	//		while (!eof() && length < 255) {
	//			unsigned char ch = *_ptr;
	//			if (strchr(of, ch)) { // valid character
	//				_string[length++] = ch;
	//				_ptr++;
	//			}
	//			else {
	//				_string[length] = 0;
	//				return _string;
	//			}
	//		}
	//		_string[length] = 0;
	//		return _string;
	//	}

	//	static bool isNumeric(char x) {
	//		return (x >= '0' && x <= '9');
	//	}

	//	char* gets_numeric() {
	//		_string[0] = 0;

	//		int length = 0;
	//		while (!eof() && length < 255) {
	//			unsigned char ch = *_ptr;
	//			if (isNumeric(ch)) { // valid character
	//				_string[length++] = ch;
	//				_ptr++;
	//			}
	//			else {
	//				_string[length] = 0;
	//				return _string;
	//			}
	//		}
	//		_string[length] = 0;
	//		return _string;
	//	}

	//	static bool isHexadecimal(char x) {
	//		return (x >= 'A' && x <= 'F') || (x >= '0' && x <= '9');
	//	}

	//	char* gets_hex() {
	//		_string[0] = 0;

	//		int length = 0;
	//		while (!eof() && length < 255) {
	//			unsigned char ch = *_ptr;
	//			if (isHexadecimal(ch)) { // valid character
	//				_string[length++] = ch;
	//				_ptr++;
	//			}
	//			else {
	//				_string[length] = 0;
	//				return _string;
	//			}
	//		}
	//		_string[length] = 0;
	//		return _string;
	//	}

	//	void gets(char* string, int length) {
	//		if ((_ptr + length) >= _end) {
	//			_ptr = _end;
	//			return;
	//		}
	//		memcpy(string, _ptr, length);
	//		string[length] = 0;
	//		_ptr += length;
	//	}

	//	/*	void gets(std::string& string, int length){
	//			if((_ptr + length) >= _end){
	//				_ptr = _end;
	//				return;
	//			}

	//	//		memcpy(string, _ptr, length);
	//	//		string[length] = 0;
	//			string.copy((char*)_ptr, length);
	//			string.append(0);

	//			_ptr += length;
	//		}*/

	//	void gets(char* string) {
	//		if (eof()) return;
	//		gets(string, getc());
	//	}

	//	/*void gets0(char* string, int length){
	//		if((_ptr + length) >= _end){
	//			_ptr = _end;
	//			return;
	//		}
	//		memcpy(string, _ptr, length);
	//		string[length] = 0;
	//		if(string[0] == 0)
	//			string[0] = ' ';
	//		_ptr += length;
	//	}*/

	//	void gets(char* string, char terminator, unsigned int length) {
	//		const BYTE_PTR _end = std::min(_ptr + length, this->_end);
	//		BYTE_PTR _offset;
	//		for (_offset = _ptr; _offset < _end; _offset++) {
	//			if (*_offset == terminator)
	//				break;
	//		}
	//		//		if(_offset != _end){
	//		const unsigned int _len = (unsigned int)(_offset - _ptr);
	//		memcpy(string, _ptr, _len);
	//		string[std::min(length - 1, _len)] = 0;
	//		//		}
	//		_ptr = _offset;
	//	}

	//	static bool isAlphaNumeric(char x) {
	//		return (x >= 'a' && x <= 'z') || (x >= 'A' && x <= 'Z') || (x >= '0' && x <= '9');
	//	}

	//	void gettag(char* string) {
	//		while (isAlphaNumeric(*_ptr)) {
	//			*string++ = *_ptr++;
	//		}
	//		*string = 0;
	//	}

	//	void getcs(char* string) {
	//		if (_ptr > _end) {
	//			string[0] = 0;
	//			return;
	//		}
	//		const int length = *_ptr;
	//		if ((_ptr + length) > _end) {
	//			string[0] = 0;
	//			return;
	//		}
	//		_ptr++;
	//		memcpy(string, _ptr, length);
	//		_ptr += length;
	//	}

	//	int read(void* to, const int size) {
	//		if ((_ptr + size) > _end) {
	//			_ptr = _end;
	//			return 0;
	//		}
	//		memcpy(to, _ptr, size);
	//		_ptr += size;
	//		return size;
	//	}

	//	void skip(const int size) {
	//		if ((_ptr + size) > _end) {
	//			_ptr = _end;
	//			return;
	//		}
	//		_ptr += size;
	//	}

	//	void skip_any(char token) {
	//		while (!eof()) {
	//			if (*_ptr != token)
	//				return;
	//			_ptr++;
	//		}
	//	}

	//	void skip_any(const char* tokens) {
	//		while (!eof()) {
	//			const char* pTokens = tokens;
	//			while (*pTokens != '\0') {
	//				if (*_ptr == *pTokens)
	//					break;
	//				pTokens++;
	//			}
	//			if (*pTokens)
	//				_ptr++;
	//			else
	//				return;
	//		}
	//	}

	//	bool skip_to(char token) {
	//		while (!eof()) {
	//			if (*_ptr == token)
	//				return true;
	//			_ptr++;
	//		}
	//		return false;
	//	}

	//	bool skip_to(const char* token) {
	//		size_t length = strlen(token);
	//		while (!eof()) {
	//			if (!memcmp(token, _ptr, length)) {
	//				_ptr += length;
	//				return true;
	//			}
	//			_ptr++;
	//		}
	//		return false;
	//	}

	//	void skip_to_any(const char* tokens) {
	//		while (!eof()) {
	//			const char* pTokens = tokens;
	//			while (*pTokens != '\0') {
	//				if (*_ptr == *pTokens++)
	//					return;
	//			}
	//			_ptr++;
	//		}
	//	}

	//	bool match_i(const char* stuff) {													// matches given text with file
	//		size_t length = strlen(stuff);																	// (reset expectation)
	//		if (!_strnicmp(stuff, (const char*)_ptr, length)) {
	//			_ptr += length;
	//			return true;
	//		}
	//		return false;
	//	}

	//	bool match(const char* stuff) {													// matches given text with file
	//		size_t length = strlen(stuff);																	// (reset expectation)
	//		if (!memcmp(stuff, _ptr, length)) {
	//			_ptr += length;
	//			return true;
	//		}
	//		return false;
	//	}																																				//

	//	bool match(char stuff) {													// matches given text with file
	//		if (*_ptr == stuff) {
	//			_ptr++;
	//			return true;
	//		}
	//		return false;
	//	}

	//	// in-place character replacement
	//	int replace(BYTE find, BYTE replace) {
	//		int nbReplaced = 0;
	//		BYTE_PTR ptr = _buf;
	//		while (ptr < _end) {
	//			if (*ptr == find)
	//				*ptr = replace;
	//			nbReplaced++;
	//			ptr++;
	//		}
	//		return nbReplaced;
	//	}

	//	// in-place phrase replacement
	//	int replace_fast(const char* find, const char* replace) {
	//		// build new string
	//		const char* str = (const char*)_buf;
	//		const char* end = (const char*)_end;
	//		const int length = (int)strlen(replace);
	//		int nbReplaced = 0;

	//		while (str < end) {
	//			if (!memcmp(str, find, length)) { // match
	//				memcpy((void*)str, replace, length);
	//				str += length;
	//				nbReplaced++;
	//			}
	//			else {
	//				str++;
	//			}
	//		}
	//		return nbReplaced;
	//	}

	//	int replace(const char* find, const char* replace) {
	//		const int cbFind = (int)strlen(find);
	//		const int cbReplace = (int)strlen(replace);
	//		if (cbFind == cbReplace) // no memory re-allocation required
	//			return replace_fast(find, replace);

	//		// build new string
	//		std::string new_str;
	//		const char* str = (const char*)_buf;
	//		const char* last = str;
	//		const char* end = (const char*)_end;
	//		int nbReplaced = 0;

	//		while (str < end) {
	//			if (!memcmp(str, find, cbFind)) { // match
	//				new_str.append(last, str - last); // catch-up
	//				new_str += replace;
	//				str += cbFind;
	//				last = str;
	//				nbReplaced++;
	//			}
	//			else {
	//				str++;
	//			}
	//		}
	//		if (last < end)
	//			new_str.append(last, end - last);

	//		// replace buffer with new string
	//		create((int)new_str.length());
	//		memcpy(_buf, new_str.data(), new_str.length());
	//		return nbReplaced;
	//	}

	//	bool match_any(const char* stuffs) {
	//		while (*stuffs != '\0') {
	//			if (*_ptr == *stuffs++) {
	//				_ptr++;
	//				return true;
	//			}
	//		}
	//		return false;
	//	}

	//	unsigned int length() const { return _len; }
	//	const BYTE_PTR buffer() const { return _buf; }
	//	BYTE_PTR buffer() { return _buf; }
	//	BYTE_PTR pointer() { return _ptr; }
	//	BYTE_PTR* ppointer() { return &_ptr; }

	//	unsigned int offset() const { return (unsigned int)(_ptr - _buf); }
	//	bool seek(unsigned int offset) {
	//		_ptr = _buf + offset;
	//		if (_ptr > _end) {
	//			_ptr = _end;
	//			return false;
	//		}
	//		else return true;
	//	}
	//protected:
	//	BYTE_PTR _buf;
	//	unsigned int _len;

	//	BYTE_PTR _end;
	//	BYTE_PTR _ptr;

	//	char _string[256];
	};

	/// String of characters representing text.
	template<int SIZE>
	struct Text {
		/// The character buffer.
		char string[SIZE + 1] = { 0 };

		/// Maximum size of the string.
		int capacity() const { return SIZE; }

		/// Automatic cast to constant C-string.
		operator const char* () const { return string; }

		/// Return constant C-string.
		const char* c_str() const { return string; }

		/// Create a new Text object from a C-string.
		static Text from(const char* in) {
			Text text;
			text = in;
			return text;
		}

		/// Assign C-String to Text object.
		void operator=(const char* in) {
			memcpy(string, in, SIZE);
			string[SIZE] = 0;
		}

		///  Returns true if Text matches the given C-string.
		bool operator==(const char* in) const {
			return strcmp(string, in) == 0;
		}

		///  Returns true if Text does not matches the given C-string.
		bool operator!=(const char* in) const {
			return !operator==(in);
		}
	};

	/// A short Text object used to label controls.
	typedef Text<32> Caption;

	struct Output;

	struct relative;

	struct Control;

	/// A mono audio signal (equivalent to a float).
	struct signal {
		float value;

		/// Create signal from a constant.
		signal(constant initial) : value(initial.f) {}

		/// Create signal from a 32-bit float..
		signal(const float initial = 0.f) : value(initial) {}

		/// Create signal from a 64-bit double.
		signal(const double initial) : value((const float)initial) {}

		/// Create signal from an 32-bit signed integer.
		signal(const int value) : value((const float)value) {}

		/// Feedback operator (prevents further processing of returned value).
		const signal& operator<<(const signal& input) {
			value = input;
			return *this;
		}

		/// Stream operator (feedforward; allows further processing)
		signal& operator>>(signal& destination) const {
			destination.value = value;
			return destination;
		}

		/// Assign processed output of \a in to signal.
		signal& operator=(Output& in);
		/// Adds processed output of \a in to signal.
		signal& operator+=(Output& in);

		/// Add (mix) another signal to the signal.
		signal& operator+=(const signal& x) { value += x.value; return *this; }
		/// Subtract another signal from the signal.
		signal& operator-=(const signal& x) { value -= x.value; return *this; }
		/// Multiply (modulate) signal by another signal.
		signal& operator*=(const signal& x) { value *= x.value; return *this; }
		/// Divide signal by another signal.
		signal& operator/=(const signal& x) { value /= x.value; return *this; }

		/// Add the current value of a UI control to the signal.
		signal& operator+=(const Control& x);
		/// Subtract the current value of a UI control from the signal.
		signal& operator-=(const Control& x);
		/// Multiply the signal by the current value of a UI control.
		signal& operator*=(const Control& x);
		/// Divide the signal by the current value of a UI control.
		signal& operator/=(const Control& x);

		/// Add the specified amount to the signal.
		signal& operator+=(float x) { value += x; return *this; }
		/// Subtract the specified amount from the signal.
		signal& operator-=(float x) { value -= x; return *this; }
		/// Multiply signal by the specified amount.
		signal& operator*=(float x) { value *= x; return *this; }
		/// Divide signal by the specified amount.
		signal& operator/=(float x) { value /= x; return *this; }

		/// Add the specified amount to the signal.
		signal& operator+=(double x) { value += (float)x; return *this; }
		/// Subtract the specified amount from the signal.
		signal& operator-=(double x) { value -= (float)x; return *this; }
		/// Multiply signal by the specified amount.
		signal& operator*=(double x) { value *= (float)x; return *this; }
		/// Divide signal by the specified amount.
		signal& operator/=(double x) { value /= (float)x; return *this; }

		/// Add the specified amount to the signal.
		signal& operator+=(int x) { value += (float)x; return *this; }
		/// Subtract the specified amount from the signal.
		signal& operator-=(int x) { value -= (float)x; return *this; }
		/// Multiply signal by the specified amount.
		signal& operator*=(int x) { value *= (float)x; return *this; }
		/// Divide signal by the specified amount.
		signal& operator/=(int x) { value /= (float)x; return *this; }

		/// Add two signals together.
		signal operator+(float x) const { return value + x; }
		/// Subtract one signal from another.
		signal operator-(float x) const { return value - x; }
		/// Multiply (modulate) two signals.
		signal operator*(float x) const { return value * x; }
		/// Divide one signal by another.
		signal operator/(float x) const { return value / x; }

		/// Return a copy of the signal offset by x.
		signal operator+(double x) const { return value + (float)x; }
		/// Return a copy of the signal offset by -x.
		signal operator-(double x) const { return value - (float)x; }
		/// Return a copy of the signal scaled by x.
		signal operator*(double x) const { return value * (float)x; }
		/// Return a copy of the signal divided by.
		signal operator/(double x) const { return value / (float)x; }

		/// Return a copy of the signal offset by x.
		signal operator+(int x) const { return value + (float)x; }
		/// Return a copy of the signal offset by -x.
		signal operator-(int x) const { return value - (float)x; }
		/// Return a copy of the signal scaled by x.
		signal operator*(int x) const { return value * (float)x; }
		/// Return a copy of the signal divided by x.
		signal operator/(int x) const { return value / (float)x; }

		/// Return a copy of the signal raised to the power of x.
		signal operator^(float x) const { return power(value, x); }
		/// Return a copy of the signal raised to the power of x.
		signal operator^(double x) const { return power(value, x); }
		/// Return a copy of the signal raised to the power of x.
		signal operator^(int x) const { return power(value, x); }

		operator const float() const { return value; }
		operator float& () { return value; }

		/// Check if the signal contains a denormal value.
		bool isDenormal() const {
			const unsigned int bits = *(const unsigned int*)&value;
			return !(bits & 0x7F800000) && (bits & 0x007FFFFF);
		}

		/// Returns the number of channels (1 = mono).
		int channels() const { return 1; }

		/// Returns a copy of the signal to treat as a relative offset (e.g. for phase modulation).
		relative operator+() const;	// unary + operator produces relative signal
		/// Returns a copy of the signal to treat as a relative offset (e.g. for phase modulation).
		relative relative() const;	//
	};

	/// @internal signal MUST compile as a float
	static_assert(sizeof(signal) == sizeof(float), "signal != float");
	IS_SIMPLE_TYPE(signal)

		/// A signal used as an offset relative to another signal.
		struct relative : public signal {};

	/// Returns a copy of the signal to treat as a relative offset (e.g. for phase modulation).
	inline relative signal::operator+() const { return { value }; }
	/// Returns a copy of the signal to treat as a relative offset (e.g. for phase modulation).
	inline relative signal::relative() const { return { value }; }

	/// Stream a built-in arithmetic value into a signal, narrowing at the signal boundary.
	template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
	inline signal& operator>>(TYPE input, signal& destination) {
		destination << signal(static_cast<float>(input));
		return destination;
	}
	/// Stream a Klang constant into a signal.
	inline signal& operator>>(const constant& input, signal& destination) {
		destination << signal(input.f);
		return destination;
	}

	/// A stateless unary C/C++ function that maps one float sample to another.
	using UnaryFunction = float(float);

	/// Apply an ordinary unary function within a signal-flow expression.
	inline signal operator>>(signal input, UnaryFunction& function) {
		return function(float(input));
	}


	/// A multi-channel audio signal (e.g. stereo).
	template<int CHANNELS = 2>
	struct signals {
		static_assert(CHANNELS > 0, "signals requires at least one channel");
#if !defined(__GNUC__) || defined(__clang__) // non-GNU compilers support anonymous unions; GNU compilers do not (and produce warnings/errors)
		/// @cond
		union {
			signal value[CHANNELS]; ///< Array of channel values.
			struct {
				signal l; ///< Left channel
				signal r; ///< Right channel
			};
		};
		/// @endcond

		/// Create a multi-channel signal by broadcasting the given value.
		signals(float initial = 0.f) { for (int channel = 0; channel < CHANNELS; channel++) value[channel] = initial; }
		/// Create a multi-channel signal by broadcasting the given value.
		signals(double initial) : signals((float)initial) {}
		/// Create a multi-channel signal by broadcasting the given value.
		signals(int initial) : signals((float)initial) {}
		/// Create a multi-channel signal by broadcasting the given signal.
		signals(const klang::signal& initial) { for (int channel = 0; channel < CHANNELS; channel++) value[channel] = initial; }

		/// Create a multi-channel signal with the first two channel values; remaining channels are zero.
		signals(float left, float right) : signals(0.f) { l = left; r = right; }
		/// Create a multi-channel signal with the first two channel values; remaining channels are zero.
		signals(double left, double right) : signals((float)left, (float)right) {}
		/// Create a multi-channel signal with the first two channel values; remaining channels are zero.
		signals(int left, int right) : signals((float)left, (float)right) {}

		/// Create a multi-channel signal with the given channel values.
		template <typename... Args, typename = std::enable_if_t<sizeof...(Args) == CHANNELS && (std::is_convertible_v<Args, signal> && ...)>>
		signals(Args&... initial) : value{ initial... } {}
		/// Create a multi-channel signal with the given channel values.
		template <typename... Args, typename = std::enable_if_t<sizeof...(Args) == CHANNELS && (std::is_scalar_v<Args> && ...)>>
		signals(Args... initial) : value{ initial... } {}
#else
		signal value[CHANNELS]; ///< Array of channel values.
		signal& l = value[0]; ///< Left channel
		signal& r = value[1]; ///< Right channel

		/// Create a multi-channel signal by broadcasting the given value.
		signals(float initial = 0.f) { for (int v = 0; v < CHANNELS; v++) value[v] = initial; }
		/// Create a multi-channel signal by broadcasting the given value.
		signals(double initial) : signals((float)initial) {}
		/// Create a multi-channel signal by broadcasting the given value.
		signals(int initial) : signals((float)initial) {}
		/// Create a multi-channel signal by broadcasting the given signal.
		signals(const klang::signal& initial) { for (int v = 0; v < CHANNELS; v++) value[v] = initial; }

		/// Create a multi-channel signal with the first two channel values; remaining channels are zero.
		signals(float left, float right) { l = left; r = right; for (int v = 2; v < CHANNELS; v++) value[v] = 0.f; }
		/// Create a multi-channel signal with the first two channel values; remaining channels are zero.
		signals(double left, double right) : signals((float)left, (float)right) {}
		/// Create a multi-channel signal with the first two channel values; remaining channels are zero.
		signals(int left, int right) : signals((float)left, (float)right) {}

		/// Create a multi-channel signal with the given channel values.
		template <typename... Args, typename = std::enable_if_t<sizeof...(Args) == CHANNELS && (std::is_convertible_v<Args, signal> && ...)>>
		signals(Args&... initial) : value{ initial... } {}
		/// Create a multi-channel signal with the given channel values.
		template <typename... Args, typename = std::enable_if_t<sizeof...(Args) == CHANNELS && (std::is_scalar_v<Args> && ...)>>
		signals(Args... initial) : value{ initial... } {}

		signals& operator=(const signals& input) { for (int v = 0; v < CHANNELS; v++) value[v] = input[v]; return *this; }
#endif
		/// Evaluate a mono Klang object once and broadcast its signal to every channel.
		template<typename TYPE, std::enable_if_t<!std::is_arithmetic_v<std::decay_t<TYPE>> &&
			!std::is_same_v<std::decay_t<TYPE>, klang::signal> && std::is_convertible_v<TYPE&, klang::signal>, int> = 0>
		signals(TYPE& initial) {
			const klang::signal mono = initial;
			for (int channel = 0; channel < CHANNELS; channel++)
				value[channel] = mono;
		}

		/// Return the sum of all channels.
		klang::signal sum() const {
			klang::signal result = 0;
			for (int channel = 0; channel < CHANNELS; channel++)
				result += value[channel];
			return result;
		}

		/// Return the arithmetic mean of all channels.
		klang::signal average() const { return sum() / float(CHANNELS); }

		/// Return the default mono downmix: the arithmetic mean of all channels.
		klang::signal mono() const { return average(); }

		/// Return a reference to the signal at the specified index (0 = left, 1 = right).
		signal& operator[](int index) { return value[index]; }
		/// Return a read-only reference to the signal  at the specified index (0 = left, 1 = right).
		const signal& operator[](int index) const { return value[index]; }

		/// Returns the number of channels in the signal.
		int channels() const { return CHANNELS; }

		/// Feedback operator (prevents further processing of returned value).
		const signals& operator<<(const signals& input) {
			return this->operator=(input);
		}

		/// Stream operator (feedforward; allows further processing).
		signals& operator>>(signals& destination) const {
			destination = *this;
			return destination;
		}

		/// Add (mix) another signal to the signal.
		signals& operator+=(const signals x) { for (int v = 0; v < CHANNELS; v++) value[v] += x[v]; return *this; }
		/// Subtract another signal from the signal.
		signals& operator-=(const signals x) { for (int v = 0; v < CHANNELS; v++) value[v] -= x[v]; return *this; }
		/// Multiply (modulate) signal by another signal.
		signals& operator*=(const signals x) { for (int v = 0; v < CHANNELS; v++) value[v] *= x[v]; return *this; }
		/// Divide signal by another signal.
		signals& operator/=(const signals x) { for (int v = 0; v < CHANNELS; v++) value[v] /= x[v]; return *this; }

		/// Add two multi-channel signals together.
		signals operator+(const signals x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] += x[v]; return s; }
		/// Subtract one multi-channel signal from another.
		signals operator-(const signals x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] -= x[v]; return s; }
		/// Multiply (modulate) two multi-channel signals.
		signals operator*(const signals x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] *= x[v]; return s; }
		/// Divide one multi-channel signal by another.
		signals operator/(const signals x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] /= x[v]; return s; }

		//signals& operator+=(const signal x) { for (int v = 0; v < CHANNELS; v++) value[v] += x; return *this; }
		//signals& operator-=(const signal x) { for (int v = 0; v < CHANNELS; v++) value[v] -= x; return *this; }
		//signals& operator*=(const signal x) { for (int v = 0; v < CHANNELS; v++) value[v] *= x; return *this; }
		//signals& operator/=(const signal x) { for (int v = 0; v < CHANNELS; v++) value[v] /= x; return *this; }

		/// Return a copy of the multi-channel signal, adding a mono signal to each channel.
		signals operator+(const signal x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] += x; return s; }
		/// Return a copy of the multi-channel signal, subtracting a mono signal from each channel.
		signals operator-(const signal x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] -= x; return s; }
		/// Return a copy of the multi-channel signal, multiplying (modulating) each channel by a mono signal.
		signals operator*(const signal x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] *= x; return s; }
		/// Return a copy of the multi-channel signal, dividing each channel by a mono signal.
		signals operator/(const signal x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] /= x; return s; }

		/// Return a copy of the signal with each channel offset by x.
		signals operator+(float x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] += x; return s; }
		/// Return a copy of the signal with each channel offset by -x.
		signals operator-(float x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] -= x; return s; }
		/// Return a copy of the signal  with each channel scaled by x.
		signals operator*(float x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] *= x; return s; }
		/// Return a copy of the signal with each channel divided by x.
		signals operator/(float x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] /= x; return s; }

		/// Return a copy of the signal with each channel offset by x.
		signals operator+(double x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] += x; return s; }
		/// Return a copy of the signal with each channel offset by -x.
		signals operator-(double x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] -= x; return s; }
		/// Return a copy of the signal  with each channel scaled by x.
		signals operator*(double x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] *= x; return s; }
		/// Return a copy of the signal with each channel divided by x.
		signals operator/(double x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] /= x; return s; }

		/// Return a copy of the signal with each channel offset by x.
		signals operator+(int x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] += x; return s; }
		/// Return a copy of the signal with each channel offset by -x.
		signals operator-(int x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] -= x; return s; }
		/// Return a copy of the signal  with each channel scaled by x.
		signals operator*(int x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] *= x; return s; }
		/// Return a copy of the signal with each channel divided by x.
		signals operator/(int x) const { signals s = *this; for (int v = 0; v < CHANNELS; v++) s[v] /= x; return s; }
	};

	/// Return a copy of the signal with each channel offset by x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator+(float x, const signals<CHANNELS>& y) { return y + x; }
	/// Return a copy of the signal with each channel subtracted from  x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator-(float x, const signals<CHANNELS>& y) { return -y + x; }
	/// Return a copy of the signal  with each channel scaled by x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator*(float x, const signals<CHANNELS>& y) { return y * x; }
	/// Return a copy of the signal with each channel divided into x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator/(float x, const signals<CHANNELS>& y) {
		signals<CHANNELS> s = { 0.f };
		for (int c = 0; c < CHANNELS; c++)
			s[c] = x / y[c];
		return std::move(s);
	}

	/// @cond
	/// Helper class for converting units / quantities
	struct Conversion : public signal {
		using signal::signal;
		//        operator klang::signal& () { return signal; };
	};
	/// @endcond

	/// A phase or wavetable increment.
	struct increment {
		float amount; ///< The current phase.
		const float size; ///< The length of a a full cycle (e.g. 2 pi or wavetable size)

		/// Create a phase increment (default to radians).
		increment(float amount, const float size = 2 * pi) : amount(amount), size(size) {}
		/// Create a phase increment (wavetable size).
		increment(float amount, int size) : amount(amount), size((float)size) {}
		/// Create a phase increment.
		increment(float amount, double size) : amount(amount), size((float)size) {}

		/// Set current phase.
		increment& operator=(float in) { amount = in; return *this; }
	};

	/// A signal used as a control parameter.
	struct param : public signal {
		param(constant in) : signal(in.f) {}
		param(const float initial = 0.f) : signal(initial) {}
		param(const signal& in) : signal(in) {}
		param(signal& in) : signal(in) {}
		param(Control& in); // see Control declaration
		template<typename SOURCE, std::enable_if_t<!std::is_arithmetic_v<std::decay_t<SOURCE>> &&
			!std::is_base_of_v<signal, std::decay_t<SOURCE>> &&
			!std::is_same_v<std::decay_t<SOURCE>, Control> &&
			std::is_convertible_v<SOURCE&&, const signal&>, int> = 0>
		param(SOURCE&& source)
			: signal(static_cast<const signal&>(std::forward<SOURCE>(source))) {}

		param& operator+=(const increment& increment) {
			value += increment.amount;
			if (value >= increment.size)
				value -= increment.size;
			return *this;
		}
	};

	// param should also be binary compatible with float / signal
	static_assert(sizeof(param) == sizeof(float), "param != float");

	// support left-to-right and right-to-left signal flow
	inline static param& operator>>(param& from, param& to) {
		to << from;
		return to;
	}

	/// @cond
	struct params {
		param* parameters;
		const int size;

		params(param p) : parameters(new param[1]), size(1) { parameters[0] = p; }
		params(std::initializer_list<param> params) : parameters(new param[params.size()]), size((int)params.size()) {
			int index = 0;
			for (param p : params)
				parameters[index++] = p;
		}

		param& operator[](int index) { return parameters[index]; }
	};
	/// @endcond

	inline float fast_mod(float x, float y) {
		const unsigned int i = (((unsigned int)(x * (float(UINT_MAX) + 1.f) / y)) >> 9) | 0x3f800000;
		return (*(const float*)&i - 1.f) * y;
	}

	inline double fast_mod(double x, double y) {
		const unsigned long long i = (((unsigned long long)(x * (double(ULLONG_MAX) + 1.0) / y)) >> 12ULL) | 0x7FF0000000000000ULL;
		return (*(const double*)&i - 1.0) * y;
	}

	inline float fast_mod1(float x) {
		const unsigned int i = ((unsigned int)(x * (float(UINT_MAX) + 1.f)) >> 9) | 0x3f800000;
		return *(const float*)&i - 1.f;
	}

	inline double fast_mod1(double x) {
		const unsigned long long i = (((unsigned long long)(x * (double(ULLONG_MAX) + 1.0))) >> 12ULL) | 0x7FF0000000000000ULL;
		return (*(const double*)&i - 1.0);
	}

	inline float fast_mod2pi(float x) {
		constexpr float twoPi = float(2.0 * 3.1415926535897932384626433832795);
		const unsigned int i = (((unsigned int)(x * (float(UINT_MAX) + 1.f) / twoPi)) >> 9) | 0x3f800000;
		return (*(const float*)&i - 1.f) * twoPi;
	}

	inline float fast_modp(unsigned int x) {
		constexpr float twoPi = float(2.0 * 3.1415926535897932384626433832795);
		const unsigned int i = (x >> 9) | 0x3f800000;
		return (*(const float*)&i - 1.f) * twoPi;
	}

	inline double fast_mod2pi(double x) {
		constexpr double twoPi = (2.0 * 3.1415926535897932384626433832795);
		const unsigned long long i = (((unsigned long long)(x * (double(ULLONG_MAX) + 1.0) / twoPi)) >> 12ULL) | 0x7FF0000000000000ULL;
		return (*(const double*)&i - 1.0) * twoPi;
	}

	template<int SIZE>
	inline double fast_modi(double x) {
		constexpr double size = double(SIZE);
		constexpr double sizeInv = 1.0 / double(SIZE);
		const unsigned long long i = (((unsigned long long)(x * (double(ULLONG_MAX) + 1.0) * sizeInv)) >> 12ULL) | 0x7FF0000000000000ULL;
		return (*(const double*)&i - 1.0) * size;
	}

	/// Matrix processor
	//template<int X, int Y = X>
	struct Matrix {
		float v[4][4] = { };

		float* operator[](int col) { return v[col]; }
		const float* operator[](int col) const { return v[col]; }

		float& operator()(int col, int row) { return v[col][row]; }
		float operator()(int col, int row) const { return v[col][row]; }

		signals<4> operator<<(const signals<4>& in) const {
			return { v[0][0] * in[0] + v[0][1] * in[1] + v[0][2] * in[2] + v[0][3] * in[3],
					 v[1][0] * in[0] + v[1][1] * in[1] + v[1][2] * in[2] + v[1][3] * in[3],
					 v[2][0] * in[0] + v[2][1] * in[1] + v[2][2] * in[2] + v[2][3] * in[3],
					 v[3][0] * in[0] + v[3][1] * in[1] + v[3][2] * in[2] + v[3][3] * in[3] };
		}
	};

	inline signals<4> operator*(const signals<4>& in, const Matrix& m) {
		return { m[0][0] * in[0] + m[0][1] * in[1] + m[0][2] * in[2] + m[0][3] * in[3],
				 m[1][0] * in[0] + m[1][1] * in[1] + m[1][2] * in[2] + m[1][3] * in[3],
				 m[2][0] * in[0] + m[2][1] * in[1] + m[2][2] * in[2] + m[2][3] * in[3],
				 m[3][0] * in[0] + m[3][1] * in[1] + m[3][2] * in[2] + m[3][3] * in[3] };
	}

	inline signals<4> operator>>(const signals<4>& in, const Matrix& m) { return operator*(in, m); }

	/// @cond
	template<typename TYPE, typename _TYPE>
	struct phase {
		static constexpr TYPE twoPi = TYPE(2.0 * 3.1415926535897932384626433832795);

		// represent phase using full range of uint32
		// (integer math, no conditionals, free oversampling)
		_TYPE i = 0;

		// convert float [0, 2pi) to uint32
		phase(TYPE phase = 0) {
			if constexpr (std::is_same<TYPE, double>()) {
				constexpr TYPE FUINTMAX = TYPE(ULLONG_MAX + 1.0) / twoPi; // (float)INT_MAX + 1.f;
				phase *= FUINTMAX;
				i = (_TYPE)phase;
			}
			else if constexpr (std::is_same<TYPE, float>()) {
				constexpr TYPE FUINTMAX = TYPE(UINT_MAX + 1.0) / twoPi; // (float)INT_MAX + 1.f;
				phase *= FUINTMAX;
				i = (_TYPE)phase;
			}
		}

		// convert uint32 to float [0, 1)
		operator TYPE() const {
			const _TYPE phase = (i >> 12ULL) | 0x3FF0000000000000ULL;
			return (*(const TYPE*)&phase - TYPE(1.0)) * twoPi;
		}

		//static void test() {
		//	phase p;
		//	assert((float)(p = 0.f).radians() == 0.f);
		//	assert((float)(p = pi / 2).radians() == pi / 2);
		//	assert((float)(p = pi).radians() == pi);
		//	assert((float)(p = 3 * pi / 2).radians() == 3 * pi / 2);
		//	assert((float)(p = 2 * pi).radians() == 0.f);
		//}
	};
	/// @endcond

	/// Control parameter (phase)
	struct Phase : public param {
		//INFO("Phase", 0.f, 0.f, 1.0f)
		using param::param;
		/*Phase(const float p = 0.f) : param(p) { };*/

		/// Wrap a finite phase to [0, cycle); invalid values become zero.
		static float wrap(float phase, float cycle = 2 * pi) {
			if (!std::isfinite(phase) || !std::isfinite(cycle) || cycle <= 0) return 0;
			const float turn = cycle;
			if (phase >= 0 && phase < turn) return phase;
			phase = std::fmod(phase, turn);
			return phase < 0 ? phase + turn : phase;
		}

		/// Return this phase plus an optional offset, wrapped to one turn.
		float wrapped(float offset = 0) const { return wrap(value + offset); }

		param& operator+=(float step) {
			value += step;
			if (value < 0 || value >= (2 * pi))
				value = wrap(value);
			return *this;
		}

		param& operator+=(const increment& step) {
			value += step.amount;
			if (value < 0 || value >= step.size)
				value = wrap(value, step.size);
			return *this;
		}

		Phase operator+(const increment& step) const {
			return wrap(value + step.amount, step.size);
		}

		Phase operator%(float modulus) {
			return fast_mod(value, modulus);
		}
	};

	struct Frequency;

	/// Control parameter (pitch)
	struct Pitch : public param {
		//INFO("Pitch", 60.f, 0.f, 127.f)
		using param::param;

		//Pitch(float p = 60.f) : param(p) { };
		//Pitch(int p) : param((float)p) { };

		// convert note number to pitch class and octave (e.g. C#5)
		const char* text() const {
			THREAD_LOCAL static char buffer[32] = { 0 };
			const char* const notes[12] = { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
			snprintf(buffer, 32, "%s%d", notes[(int)value % 12], (int)value / 12);
			return buffer;
		}

		const Pitch* operator->() {
			Frequency = 440.f * power(2.f, (value - 69.f) / 12.f);
			return this;
		}

		THREAD_LOCAL static Conversion Frequency;

		template<typename TYPE>	Pitch operator+(TYPE in) { return value + in; }
		template<typename TYPE>	Pitch operator-(TYPE in) { return value - in; }
		template<typename TYPE>	Pitch operator*(TYPE in) { return value * in; }
		template<typename TYPE>	Pitch operator/(TYPE in) { return value / in; }
	};

	THREAD_LOCAL inline Conversion Pitch::Frequency;

	//	inline THREAD_LOCAL Pitch::Convert Pitch::Frequency;

		/// Control parameter (frequency)
	struct Frequency : public param {
		//INFO("Frequency", 1000.f, -FLT_MAX, FLT_MAX)
		using param::param;
		Frequency(float f = 1000.f) : param(f) {};

		/// Convert a positive frequency in Hz to MIDI pitch.
		const Frequency* operator->() const {
			Pitch = 69.0 + 12.0 * std::log2(double(value) / 440.0);
			return this;
		}

		THREAD_LOCAL static Conversion Pitch;
	};

	THREAD_LOCAL inline Conversion Frequency::Pitch;

	/// Frequency in hertz.
	using Hz = Frequency;

	/// Sample rate constants
	static struct SampleRate {
		float f;        ///< sample rate (float)
		int i;          ///< sample rate (integer)
		double d;       ///< sample rate (double)
		float inv;      ///< 1 / sample rate (inverse)
		float w;        ///< angular frequency (omega)
		float nyquist;  ///< nyquist frequency (f / 2)

		SampleRate(float sr) : f(sr), i(int(sr + 0.001f)), d((double)sr), inv(sr != 0 ? 1.f / sr : 0.f), w(2.0f * pi * inv), nyquist(sr / 2.f) {}

		operator float() { return f; }
	} fs(44100); // sample rate

	struct Amplitude;

	/// Control parameter (idecibels)
	struct dB : public param {
		//INFO("dB", 0.f, -FLT_MAX, FLT_MAX)
		using param::param;

		dB(float gain = 0.f) : param(gain) {};

		const dB* operator->() const {
			Amplitude = power(10, value * 0.05f);
			return this;
		}

		THREAD_LOCAL static Conversion Amplitude;
	};

	/// Control parameter (linear amplitude)
	struct Amplitude : public param {
		//INFO("Gain", 1.f, -FLT_MAX, FLT_MAX)
		using param::param;

		Amplitude(float a = 1.f) : param(a) {};
		Amplitude(const dB& db) {
			value = power(10, db.value * 0.05f); // 10 ^ (db * 0.05f);
		};

		//dB operator >> (dB) const {
		//	return 20.f * log10f(value);
		//}
		//operator dB() const {
		//	return 20.f * log10f(value);
		//}

		const Amplitude* operator->() const {
			dB = 20.f * log10f(value);
			return this;
		}

		THREAD_LOCAL static Conversion dB;
	};

	THREAD_LOCAL inline Conversion dB::Amplitude;
	THREAD_LOCAL inline Conversion Amplitude::dB;

	/// Control parameter (velocity)
	typedef Amplitude Velocity;

	/// UI control / parameter
	struct Control
	{
		enum Type
		{
			NONE,	// no control (list terminator)
			ROTARY,	// rotary knob (dial/pot)
			BUTTON, // push button (trigger)
			TOGGLE, // on/off switch (toggle)
			SLIDER, // linear slider (fader)
			MENU,   // drop-down list (menu; up to 128 items)
			METER,  // level meter (read-only: use setParameter() to set value)
			WHEEL,  // MIDI control (Pitch Bend / Mod Wheel only)
		};

		/// Control size
		struct Size
		{
			Size(int x = -1, int y = -1, int width = -1, int height = -1)
				: x(x), y(y), width(width), height(height) {
			}

			int x;
			int y;
			int width;
			int height;

			bool isAuto() const { return x == -1 && y == -1 && width == -1 && height == -1; }
			bool isRelative() const { return x != -1 && y != -1; }
		};

		// Control Group
		struct Group {					// 48 bytes
			Caption name;				// 36 bytes (32+1 aligned)
			Control::Size size;			// 4 bytes
			unsigned int start = 0;		// 4 bytes
			unsigned int length = 0;	// 4 bytes

			bool contains(unsigned int c) const { return c >= start && c < (start + length); }
		};

		typedef Array<Caption, 128> Options;

		Caption name;           // name for control label / saved parameter
		Type type = NONE;       // control type (see above)

		float min;              // minimum control value (e.g. 0.0)
		float max;              // maximum control value (e.g. 1.0)
		float initial;          // initial value for control (e.g. 0.0)

		Size size;              // position (x,y) and size (height, width) of the control (use AUTO_SIZE for automatic layout)
		Options options;        // text options for menus and group buttons

		signal value;           // current control value
		signal smoothed;		// smoothed control value (filtered)

		operator signal& () { return value; }
		operator signal () const { return value; }
		operator param() const { return value; }
		operator float() const { return value.value; }

		static constexpr float smoothing = 0.999f;
		signal smooth() { return smoothed = smoothed * smoothing + (1.f - smoothing) * value; }

		float range() const { return max - min; }
		float normalise(float value) const { return range() ? (value - min) / range() : std::clamp(value, 0.f, 1.f); }
		float normalised() const { return range() ? (value.value - min) / range() : std::clamp(value.value, 0.f, 1.f); }
		void setNormalised(float norm) { value.value = norm * range() + min; }

		operator Control* () { return this; }

		Control& set(float x) {
			value = std::clamp(x, min, max);
			return *this;
		}

		template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
		Control& operator=(TYPE input) { return set(static_cast<float>(input)); }
		template<typename TYPE, std::enable_if_t<!std::is_arithmetic_v<std::decay_t<TYPE>> &&
			!std::is_same_v<std::decay_t<TYPE>, Control> && std::is_convertible_v<TYPE&&, signal>, int> = 0>
		Control& operator=(TYPE&& input) {
			const signal sample = std::forward<TYPE>(input);
			return set(sample);
		}

		Control& operator+=(float x) { value += x; return *this; }
		Control& operator*=(float x) { value *= x; return *this; }
		Control& operator-=(float x) { value -= x; return *this; }
		Control& operator/=(float x) { value /= x; return *this; }

		//float operator+(float x) const { return value + x; }
		//float operator*(float x) const { return value * x; }
		//float operator-(float x) const { return value - x; }
		//float operator/(float x) const { return value / x; }

		template<typename TYPE> signal operator+(const Control& x) const { return value + x.operator klang::signal(); }
		template<typename TYPE> signal operator*(const Control& x) const { return value * x.operator klang::signal(); }
		template<typename TYPE> signal operator-(const Control& x) const { return value - x.operator klang::signal(); }
		template<typename TYPE> signal operator/(const Control& x) const { return value / x.operator klang::signal(); }

		template<typename TYPE> float operator+(TYPE& x) const { return value + (signal)x; }
		template<typename TYPE> float operator*(TYPE& x) const { return value * (signal)x; }
		template<typename TYPE> float operator-(TYPE& x) const { return value - (signal)x; }
		template<typename TYPE> float operator/(TYPE& x) const { return value / (signal)x; }

		Control& operator<<(const signal& input) { return operator=(input); }
		template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
		Control& operator<<(TYPE input) { return operator=(input); }
	};

	inline signal& signal::operator+=(const Control& x) { return operator+=(x.value); }
	inline signal& signal::operator-=(const Control& x) { return operator-=(x.value); }
	inline signal& signal::operator*=(const Control& x) { return operator*=(x.value); }
	inline signal& signal::operator/=(const Control& x) { return operator/=(x.value); }

	const Control::Size Automatic = { -1, -1, -1, -1 };
	const Control::Options NoOptions;

	/// Return a copy of the signal with each channel offset by x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator+(const Control& x, const signals<CHANNELS>& y) { return y + x.value; }
	/// Return a copy of the signal with each channel subtracted from  x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator-(const Control& x, const signals<CHANNELS>& y) { return -y + x.value; }
	/// Return a copy of the signal  with each channel scaled by x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator*(const Control& x, const signals<CHANNELS>& y) { return y * x.value; }
	/// Return a copy of the signal with each channel divided into x.
	template<int CHANNELS = 2> inline signals<CHANNELS> operator/(const Control& x, const signals<CHANNELS>& y) {
		signals<CHANNELS> s = { 0.f };
		for (int c = 0; c < CHANNELS; c++)
			s[c] = x.value / y[c];
		return std::move(s);
	}

	/// Mapped UI control
	struct ControlMap {
		Control* control;

		ControlMap() : control(nullptr) {};
		ControlMap(Control& control) : control(&control) {};

		operator Control& () { return *control; }
		operator signal& () { return control->value; }
		operator const signal& () const { return control->value; }
		operator param() const { return control->value; }
		operator float() const { return control->value; }
		signal smooth() { return control->smooth(); }

		ControlMap& operator=(Control& mapped) { control = &mapped; return *this; }
		template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
		ControlMap& operator=(TYPE input) { *control = input; return *this; }
		template<typename TYPE, std::enable_if_t<!std::is_arithmetic_v<std::decay_t<TYPE>> &&
			!std::is_same_v<std::decay_t<TYPE>, ControlMap> && !std::is_same_v<std::decay_t<TYPE>, Control> &&
			std::is_convertible_v<TYPE&&, signal>, int> = 0>
		ControlMap& operator=(TYPE&& input) { *control = std::forward<TYPE>(input); return *this; }

		Control& operator<<(const signal& input) { return *control << input; }
		template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
		Control& operator<<(TYPE input) { return *control << input; }
	};

	IS_SIMPLE_TYPE(Control);

	inline param::param(Control& in) : signal(in.value) {}

	inline static Control Dial(const char* name, float min = 0.f, float max = 1.f, float initial = 0.f, Control::Size size = Automatic)
	{
		return { Caption::from(name), Control::ROTARY, min, max, initial, size, NoOptions, initial };
	}

	inline static Control Button(const char* name, Control::Size size = Automatic)
	{
		return { Caption::from(name), Control::BUTTON, 0, 1, 0.f, size, NoOptions, 0.f };
	}

	inline static Control Toggle(const char* name, bool initial = false, Control::Size size = Automatic)
	{
		return { Caption::from(name), Control::TOGGLE, 0, 1, initial ? 1.f : 0.f, size, NoOptions, initial ? 1.f : 0.f };
	}

	inline static Control Slider(const char* name, float min = 0.f, float max = 1.f, float initial = 0.f, Control::Size size = Automatic)
	{
		return { Caption::from(name), Control::SLIDER, min, max, initial, size, NoOptions, initial };
	}

	template<typename... Options>
	static Control Menu(const char* name, const Options... options)
	{
		Control::Options menu;
		const char* strings[] = { options... };
		int nbValues = sizeof...(options);
		for (int p = 0; p < nbValues; p++)
			menu.add(Caption::from(strings[p]));
		return { Caption::from(name), Control::MENU, 0, menu.size() - 1.f, 0, Automatic, menu, 0 };
	}

	template<typename... Options>
	static Control Menu(const char* name, Control::Size size, const Options... options)
	{
		Control::Options menu;
		const char* strings[] = { options... };
		int nbValues = sizeof...(options);
		for (int p = 0; p < nbValues; p++)
			menu.add(Caption::from(strings[p]));
		return { Caption::from(name), Control::MENU, 0, menu.size() - 1.f, 0, size, menu, 0 };
	}

	inline static Control Meter(const char* name, float min = 0.f, float max = 1.f, float initial = 0.f, Control::Size size = Automatic)
	{
		return { Caption::from(name), Control::METER, min, max, initial, size, NoOptions, initial };
	}

	inline static Control PitchBend(Control::Size size = Automatic)
	{
		return { { "PITCH\nBEND" }, Control::WHEEL, 0.f, 16384.f, 8192.f, size, NoOptions, 8192.f };
	}

	inline static Control ModWheel(Control::Size size = Automatic)
	{
		return { { "MOD\nWHEEL" }, Control::WHEEL, 0.f, 127.f, 0.f, size, NoOptions, 0.f };
	}

    struct Controls;

    /// Construction-time entry: temporary controls are owned; mutable lvalues are borrowed.
    struct ControlEntry {
        enum Kind { Owned, Reference, Collection } kind = Owned;
        Control owned {};
        Control* reference = nullptr;
        Controls* collection = nullptr;

        ControlEntry(Control&& control) : owned(std::move(control)) {}
        ControlEntry(const Control& control) : owned(control) {}
        ControlEntry(Control& control) : kind(Reference), reference(&control) {}
        ControlEntry(Controls& controls) : kind(Collection), collection(&controls) {}
        ControlEntry(Controls&&) = delete;
    };

    /// Optional presentation grouping, independent of value ownership.
    struct Group {
        const char* name;
        Control::Size size;
        std::vector<ControlEntry> controls;

        Group(const char* name, std::initializer_list<ControlEntry> controls)
            : name(name), size(Automatic), controls(controls) {}
        Group(const char* name, Control::Size size, std::initializer_list<ControlEntry> controls)
            : name(name), size(size), controls(controls) {}
        // Typed legacy initializer_list<Control> variables remain value copies;
        // inline braced entries keep the new lvalue/rvalue distinction.
        template<class List, std::enable_if_t<std::is_same_v<std::decay_t<List>, std::initializer_list<Control>>, int> = 0>
        Group(const char* name, List&& list) : name(name), size(Automatic) {
            for (const auto& control : list) controls.emplace_back(control);
        }
        template<class List, std::enable_if_t<std::is_same_v<std::decay_t<List>, std::initializer_list<Control>>, int> = 0>
        Group(const char* name, Control::Size size, List&& list) : name(name), size(size) {
            for (const auto& control : list) controls.emplace_back(control);
        }
        template<class... Entries, std::enable_if_t<(std::is_constructible_v<ControlEntry, Entries&&> && ...), int> = 0>
        Group(const char* name, Entries&&... entries)
            : name(name), size(Automatic), controls { ControlEntry(std::forward<Entries>(entries))... } {}
        template<class... Entries, std::enable_if_t<(std::is_constructible_v<ControlEntry, Entries&&> && ...), int> = 0>
        Group(Entries&&... entries)
            : name(""), size(Automatic), controls { ControlEntry(std::forward<Entries>(entries))... } {}
        template<class... Entries, std::enable_if_t<(std::is_constructible_v<ControlEntry, Entries&&> && ...), int> = 0>
        Group(const char* name, Control::Size size, Entries&&... entries)
            : name(name), size(size), controls { ControlEntry(std::forward<Entries>(entries))... } {}
        template<class... Entries, std::enable_if_t<(std::is_constructible_v<ControlEntry, Entries&&> && ...), int> = 0>
        Group(Control::Size size, Entries&&... entries)
            : name(""), size(size), controls { ControlEntry(std::forward<Entries>(entries))... } {}
    };

    struct Preset;

    /** An owned control collection with optional borrowed value entries.
     * Mutable Control and Controls lvalues in a declaration borrow their values;
     * temporary factory results are owned. Referenced schemas are fixed while
     * borrowed. An individual borrowed Control must outlive this collection.
     * DSP code normally continues reading the child's original Controls object.
     * The legacy count/items/value/groups prefix and Control layout are retained;
     * the binding sidecar is internal, never the MiniPlugin host ABI record.
     */
    struct Controls : Array<Control, 128> {
        float value[128] = { 0 };
        Array<Control::Group, 10> groups;

    private:
        [[noreturn]] static void invalid(const char* message) {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
            throw std::logic_error(message);
#else
            (void)message;
            std::abort();
#endif
        }
        struct Construction { std::uint64_t ordinal = 0; };
        static const std::shared_ptr<Construction>& construction() {
            static THREAD_LOCAL auto stream = std::make_shared<Construction>();
            return stream;
        }
        struct Lifetime {
            bool alive = true;
            std::uint64_t birth;
            std::shared_ptr<Construction> creator;
            std::vector<std::shared_ptr<Lifetime>> dependencies;
            explicit Lifetime(const std::shared_ptr<Construction>& stream) : birth(++stream->ordinal), creator(stream) {}
        };
        struct Alias {
            Control* target = nullptr;
            std::shared_ptr<Lifetime> lifetime;
        };
        struct Scope {
            std::string name;
            unsigned int start = 0, length = 0;
        };
        Alias aliases[128];
        bool borrowed = false;
        bool input[128] {};
        unsigned int scopeIndex[128] {};
        Scope scopes[129];
        unsigned int scopeCount = 1;
        std::string sourceKeys[128];
        mutable std::string keys[128];
        mutable bool metadataDirty = true;
        mutable std::shared_ptr<Lifetime> lifetime;

        struct Registry {
            struct Entry { Controls* owner; Control* first; const Construction* creator; };
            std::mutex mutex;
            std::vector<Entry> collections;
        };
        static Registry& registry() { static Registry value; return value; }
        struct Origin { Alias alias; Controls* owner = nullptr; unsigned int index = 0; };
        static Origin capture(Control& control, bool& isInput) {
            auto& owners = registry();
            const std::lock_guard<std::mutex> lock(owners.mutex);
            for (const auto& entry : owners.collections) {
                if (entry.creator != construction().get()) {
                    // Inspect only immutable registry addresses, never another
                    // construction stream's changing count or metadata.
                    const auto address = reinterpret_cast<std::uintptr_t>(&control);
                    const auto first = reinterpret_cast<std::uintptr_t>(entry.first);
                    if (address >= first && address - first < sizeof(Control) * 128 &&
                        (address - first) % sizeof(Control) == 0)
                        invalid("An individual Control reference cannot cross construction threads");
                    continue;
                }
                auto* owner = entry.owner;
                for (unsigned int i = 0; i < owner->count; ++i)
                    if (&owner->items[i] == &control) {
                        isInput = owner->isInput(i);
                        return { { &control, owner->token() }, owner, i };
                    }
            }
            // Standalone Control lvalues use ordinary C++ reference lifetime.
            return { { &control, {} }, nullptr, 0 };
        }

        void mutableSchema() const {
            if (lifetime && lifetime.use_count() > 1)
                invalid("Cannot change a Controls schema while it is referenced");
        }
        std::shared_ptr<Lifetime> token() const {
            return lifetime;
        }
        static bool live(const std::shared_ptr<Lifetime>& state) {
            if (!state) return true;
            if (!state->alive) return false;
            for (const auto& dependency : state->dependencies)
                if (!live(dependency)) return false;
            return true;
        }
        static bool dependsOn(const std::shared_ptr<Lifetime>& state, const Lifetime* target) {
            if (state.get() == target) return true;
            for (const auto& dependency : state->dependencies)
                if (dependsOn(dependency, target)) return true;
            return false;
        }
        void pin(const std::shared_ptr<Lifetime>& source) {
            if (!source) return;
            if (dependsOn(source, lifetime.get())) invalid("Cyclic Controls schema reference");
            for (const auto& dependency : lifetime->dependencies)
                if (dependency == source) return;
            lifetime->dependencies.push_back(source);
        }
        std::string childIdentity(const Controls& child, char kind) const {
            if (child.lifetime->creator != lifetime->creator || child.lifetime->birth <= lifetime->birth)
                return {};
            return std::string(1, kind) + std::to_string(child.lifetime->birth - lifetime->birth);
        }
        void room(unsigned int entries) const {
            if (entries > 128 - count) invalid("Controls capacity exceeded");
        }
        bool owns(const Control* control) const {
            for (const auto& item : items) if (&item == control) return true;
            return false;
        }
        unsigned int newScope(unsigned int length, const std::string& identity) {
            if (scopeCount == 129) invalid("Controls reference capacity exceeded");
            const auto index = scopeCount++;
            const std::string base = identity.empty() ? "external:" + std::to_string(index) : identity;
            std::string name = base;
            unsigned int duplicate = 0;
            bool exists = true;
            while (exists) {
                exists = false;
                for (unsigned int previous = 1; previous < index; ++previous)
                    if (scopes[previous].name == name) { exists = true; break; }
                if (exists) name = base + "@" + std::to_string(++duplicate);
            }
            scopes[index] = { name, count, length };
            return index;
        }
        void appendOwned(const Control& control) {
            room(1);
            items[count] = control;
            aliases[count] = {};
            input[count] = false;
            scopeIndex[count] = 0;
            sourceKeys[count].clear();
            ++count;
            metadataDirty = true;
        }
        void appendReference(Control& control) {
            room(1);
            if (owns(&control)) invalid("A Controls collection cannot reference its own storage");
            Origin origin = capture(control, input[count]);
            std::string identity;
            if (origin.owner) {
                identity = childIdentity(*origin.owner, 'v');
                const char* localKey = origin.owner->key(origin.index);
                if (!identity.empty() && localKey[0]) identity += std::string("/") + localKey;
                else identity.clear();
            } else {
                identity = std::string("control/") + control.name.c_str();
                // Distinct standalone controls with identical names provide no
                // unambiguous construction identity. Do not cross-restore them.
                bool ambiguous = false;
                for (unsigned int i = 0; i < count; ++i)
                    if (aliases[i].target && !aliases[i].lifetime &&
                        std::strcmp(aliases[i].target->name.c_str(), control.name.c_str()) == 0 &&
                        aliases[i].target != &control) {
                        scopes[scopeIndex[i]].name = "external:" + std::to_string(scopeIndex[i]);
                        ambiguous = true;
                    }
                if (ambiguous) identity.clear();
            }
            const auto scope = newScope(1, identity);
            pin(origin.alias.lifetime);
            items[count] = control; // Dense legacy metadata snapshot, not the value authority.
            aliases[count] = std::move(origin.alias);
            scopeIndex[count] = scope;
            sourceKeys[count] = scopes[scope].name;
            ++count;
            borrowed = metadataDirty = true;
        }
        void appendCollection(Controls& controls) {
            if (&controls == this) invalid("A Controls collection cannot reference itself");
            room(controls.count);
            const auto scope = newScope(controls.count, childIdentity(controls, 'c'));
            pin(controls.token());
            for (unsigned int i = 0; i < controls.count; ++i) {
                Control& target = controls[i];
                if (owns(&target)) invalid("Cyclic Controls reference");
                items[count] = target;
                aliases[count].target = &target;
                aliases[count].lifetime = controls.token();
                input[count] = controls.isInput(i);
                scopeIndex[count] = scope;
                const char* localKey = controls.key(i);
                sourceKeys[count] = localKey[0] ? scopes[scope].name + "/" + localKey : "";
                ++count;
            }
            borrowed = metadataDirty = true;
        }
        void append(const ControlEntry& entry) {
            if (entry.kind == ControlEntry::Collection) appendCollection(*entry.collection);
            else if (entry.kind == ControlEntry::Reference) appendReference(*entry.reference);
            else appendOwned(entry.owned);
        }
        void refreshMetadata() const {
            if (!metadataDirty) return;
            for (unsigned int i = 0; i < count; ++i) {
                if (scopeIndex[i] && (scopes[scopeIndex[i]].name.compare(0, 9, "external:") == 0 || sourceKeys[i].empty())) {
                    keys[i].clear();
                    continue;
                }
                if (!sourceKeys[i].empty()) {
                    keys[i] = sourceKeys[i];
                    continue;
                }
                std::string path = "root";
                for (unsigned int g = 0; g < groups.count; ++g)
                    if (groups[g].contains(i)) path += std::string("/") + groups[g].name.c_str();
                path += std::string("/") + items[i].name.c_str();
                unsigned int duplicate = 0;
                for (unsigned int j = 0; j < i; ++j)
                    if (!scopeIndex[j] && std::string(items[j].name.c_str()) == items[i].name.c_str()) {
                        bool sameGroups = true;
                        for (unsigned int g = 0; g < groups.count; ++g)
                            sameGroups = sameGroups && groups[g].contains(j) == groups[g].contains(i);
                        if (sameGroups) ++duplicate;
                    }
                keys[i] = path + "/" + std::to_string(duplicate);
            }
            bool collision[128] {};
            for (unsigned int i = 0; i < count; ++i)
                for (unsigned int j = i + 1; j < count; ++j)
                    if (!keys[i].empty() && keys[i] == keys[j]) collision[i] = collision[j] = true;
            for (unsigned int i = 0; i < count; ++i) if (collision[i]) keys[i].clear();
            metadataDirty = false;
        }

    public:
        Controls() {
            lifetime = std::make_shared<Lifetime>(construction());
            scopes[0].name = "root";
            auto& owners = registry();
            const std::lock_guard<std::mutex> lock(owners.mutex);
            owners.collections.push_back({ this, items, lifetime->creator.get() });
        }
        Controls(const Controls& other) : Controls() { *this = other; }
        Controls(Controls&& other) : Controls(static_cast<const Controls&>(other)) {}
        ~Controls() {
            if (lifetime) lifetime->alive = false;
            auto& owners = registry();
            const std::lock_guard<std::mutex> lock(owners.mutex);
            owners.collections.erase(std::remove_if(owners.collections.begin(), owners.collections.end(),
                [this](const Registry::Entry& entry) { return entry.owner == this; }), owners.collections.end());
        }

        /// Resolve one actual control; ordinary owned collections take the direct path.
        Control& operator[](int index) {
            if (!borrowed || !aliases[index].target) return items[index];
            auto& alias = aliases[index];
            if (!live(alias.lifetime))
                invalid("Referenced Controls owner has been destroyed");
            return *alias.target;
        }
        const Control& operator[](int index) const {
            if (!borrowed || !aliases[index].target) return items[index];
            const auto& alias = aliases[index];
            if (!live(alias.lifetime))
                invalid("Referenced Controls owner has been destroyed");
            return *alias.target;
        }
        void clear() {
            mutableSchema();
            count = 0;
            groups.clear();
            for (auto& alias : aliases) alias = {};
            lifetime->dependencies.clear();
            for (auto& flag : input) flag = false;
            for (auto& index : scopeIndex) index = 0;
            borrowed = false;
            scopeCount = 1;
            metadataDirty = true;
        }
        // A normal copy-assignment overload also captures `controls = { child }`
        // before initializer-list conversion. Suppress that implicit overload;
        // ordinary lvalue/rvalue copying still uses this constrained template.
        Controls& operator=(const Controls&) && = delete;
        template<class Source, std::enable_if_t<std::is_same_v<std::decay_t<Source>, Controls>, int> = 0>
        Controls& operator=(Source&& source) & {
            const Controls& other = source;
            if (this == &other) return *this;
            clear();
            for (unsigned int i = 0; i < other.count; ++i) appendOwned(other[i]);
            groups = other.groups;
            for (unsigned int i = 0; i < count; ++i) input[i] = other.isInput(i);
            return *this;
        }
        Controls& operator=(std::initializer_list<klang::Group> declaration) {
            mutableSchema();
            unsigned int entries = 0, headings = 0;
            for (const auto& group : declaration) {
                for (const auto& entry : group.controls) {
                    if (entry.kind == ControlEntry::Collection) {
                        if (entry.collection == this) invalid("A Controls collection cannot reference itself");
                        for (unsigned int i = 0; i < entry.collection->count; ++i)
                            if (owns(&(*entry.collection)[i])) invalid("Cyclic Controls reference");
                        entries += entry.collection->count;
                    } else {
                        if (entry.kind == ControlEntry::Reference && owns(entry.reference))
                            invalid("A Controls collection cannot reference its own storage");
                        ++entries;
                    }
                }
                if (group.name && group.name[0]) ++headings;
            }
            if (entries > 128 || headings > 10) invalid("Controls declaration capacity exceeded");
            clear();
            for (const auto& group : declaration) {
                const auto start = count;
                for (const auto& entry : group.controls) append(entry);
                if (group.name && group.name[0]) groups.add({ Caption::from(group.name), group.size, start, count - start });
            }
            metadataDirty = true;
            return *this;
        }
        void operator+=(Control& control) { mutableSchema(); appendReference(control); }
        void operator+=(const Control& control) { mutableSchema(); appendOwned(control); }
        void operator+=(Control&& control) { mutableSchema(); appendOwned(control); }
        void operator+=(Controls& controls) { mutableSchema(); appendCollection(controls); }
        void add(const Control& control) { mutableSchema(); appendOwned(control); }
        Control* add() {
            mutableSchema();
            if (count == 128) return nullptr;
            appendOwned(Control{});
            return &items[count - 1];
        }
        void add(const char* name, Control::Type type = Control::ROTARY, float min = 0.f,
                 float max = 1.f, float initial = 0.f, Control::Size size = Automatic) {
            mutableSchema();
            Control control {};
            control.name = name; control.type = type;
            control.min = min; control.max = max; control.initial = initial;
            control.size = size; control.value = initial;
            appendOwned(control);
        }
        void add(const char* name, Control::Type type, std::initializer_list<const char*> options,
                 Control::Size size = Automatic) {
            mutableSchema();
            room(1);
            if (options.size() > 128) invalid("Control options capacity exceeded");
            Control control {};
            control.name = name; control.type = type;
            control.min = 0; control.max = static_cast<float>(options.size()) - 1;
            control.initial = 0; control.value = 0; control.size = size;
            for (const char* option : options) control.options.add(Caption::from(option));
            appendOwned(control);
        }
        bool inGroup(int index) const {
            for (unsigned int group = 0; group < groups.count; ++group)
                if (groups[group].contains(index)) return true;
            return false;
        }
        const Control::Group* getGroup(int index) const {
            for (unsigned int group = 0; group < groups.count; ++group)
                if (groups[group].contains(index)) return &groups[group];
            return nullptr;
        }
        bool changed() {
            bool result = false;
            for (unsigned int i = 0; i < count; ++i) {
                const float current = (*this)[i];
                if (current != value[i]) { value[i] = current; result = true; }
            }
            return result;
        }
        float max() const {
            float result = 0;
            for (unsigned int i = 0; i < count; ++i) result = std::max(result, std::abs(float((*this)[i])));
            return result;
        }
        float mean() const {
            float result = 0;
            for (unsigned int i = 0; i < count; ++i) result += std::abs(float((*this)[i]));
            return result / count;
        }
        float rms() const {
            float result = 0;
            for (unsigned int i = 0; i < count; ++i) { const float sample = (*this)[i]; result += sample * sample; }
            return std::sqrt(result / count);
        }
        void normalise(float target = 1, int mode = Peak) {
            if (!count) return;
            const float current = mode == Peak ? max() : mode == Mean ? mean() : rms();
            const float scale = current == 0 ? 0 : target / current;
            for (unsigned int i = 0; i < count; ++i) {
                bool duplicate = false;
                if (borrowed) for (unsigned int previous = 0; previous < i; ++previous)
                    duplicate = duplicate || &(*this)[previous] == &(*this)[i];
                if (!duplicate) (*this)[i] *= scale;
            }
        }
        void group(const char* name, unsigned int start, unsigned int length, Control::Size size = Automatic) {
            mutableSchema();
            if (groups.count == 10 || start > count || length > count - start)
                invalid("Invalid Controls group");
            groups.add({ Caption::from(name), size, start, length });
            metadataDirty = true;
        }
        template<class... Args> void set(Args... args) {
            static_assert((std::is_arithmetic_v<Args> && ...), "Controls::set() accepts scalar arguments");
            const float values[] = { static_cast<float>(args)... };
            const unsigned int n = std::min(count, static_cast<unsigned int>(sizeof...(Args)));
            for (unsigned int i = 0; i < n; ++i) (*this)[i].set(values[i]);
        }
        void set(const Preset& preset);
        Controls& operator=(const Preset& preset);

        /// Stable declaration key for metadata/retention; never a pointer or a default value.
        const char* key(int index) const { refreshMetadata(); return keys[index].c_str(); }
        const char* scope(int index) const { return scopes[scopeIndex[index]].name.c_str(); }
        int scopeStart(int index) const { return scopeIndex[index] ? static_cast<int>(scopes[scopeIndex[index]].start) : 0; }
        int scopeSize(int index) const { return scopeIndex[index] ? static_cast<int>(scopes[scopeIndex[index]].length) : static_cast<int>(count); }
        bool isInput(int index) const { return input[index]; }
        void markInput(int index, bool state = true) {
            if (index < 0 || index >= static_cast<int>(count)) return;
            mutableSchema();
            const Control* target = &(*this)[index];
            for (unsigned int i = 0; i < count; ++i)
                if (&(*this)[i] == target) input[i] = state;
        }
        bool hasReferences() const { return borrowed; }

        /// Preserve original identities when a proxy reconstructs a flat schema.
        void setMetadata(int index, const char* identity, const char* block, int start, int length, bool gameInput) {
            mutableSchema();
            if (index < 0 || index >= static_cast<int>(count) || !identity ||
                !block || !block[0] || start < 0 || length <= 0 || start > index ||
                index >= start + length || start + length > static_cast<int>(count))
                invalid("Invalid Controls metadata");
            unsigned int scope = 0;
            std::string scopeName = !identity[0] && std::strcmp(block, "root") == 0
                ? "external:metadata" + std::to_string(index) : block;
            if (scopeName != "root") {
                for (scope = 1; scope < scopeCount && scopes[scope].name != scopeName; ++scope) {}
                if (scope == scopeCount) {
                    if (scopeCount == 129) invalid("Controls scope capacity exceeded");
                    ++scopeCount;
                }
                scopes[scope] = { scopeName, static_cast<unsigned int>(start), static_cast<unsigned int>(length) };
            }
            scopeIndex[index] = scope;
            sourceKeys[index] = identity;
            markInput(index, gameInput);
            metadataDirty = true;
        }

        /// Reconstruct an earlier canonical slot when a proxy flattens aliases.
        void bindAlias(int index, int canonicalIndex) {
            mutableSchema();
            if (index <= 0 || index >= static_cast<int>(count) || canonicalIndex < 0 || canonicalIndex >= index)
                invalid("Invalid proxy control alias");
            Control* target = &(*this)[canonicalIndex];
            const auto state = aliases[canonicalIndex].lifetime;
            items[index] = *target;
            aliases[index] = { target, state };
            pin(state); // Null for this collection's own canonical storage.
            borrowed = true;
            markInput(canonicalIndex, input[canonicalIndex]);
            metadataDirty = true;
        }

        /// Refresh only the legacy contiguous metadata/value snapshot before raw ABI export.
        const Control* snapshot() {
            for (unsigned int i = 0; i < count; ++i)
                if (aliases[i].target) items[i] = (*this)[i];
            return items;
        }
        const Control* snapshot() const { return const_cast<Controls*>(this)->snapshot(); }
    };


	typedef Array<float, 128> Values;

	/// Factory preset
	struct Preset {
		Caption name = { 0 };
		Values values;
	};

	inline void Controls::set(const Preset& preset) {
		for (unsigned int p = 0; p < preset.values.count && p < count; p++)
			if (!isInput(p)) operator[](p).set(preset.values[p]);
	}

	inline Controls& Controls::operator=(const Preset& preset) {
		set(preset);
		return *this;
	}

	//template<typename... Settings>
	//static Program Preset(const char* name, const Settings... settings)
	//{	Values values;
	//	float preset[] = { (float)settings... };
	//	int nbSettings = sizeof...(settings);
	//	for(int s=0; s<nbSettings; s++)
	//		values.add(preset[s]);
	//	return { Caption::from(name), values };
	//}

	/// Factory presets
	struct Presets : Array<Preset, 128> {
		void operator += (const Preset& preset) {
			items[count++] = preset;
		}

		void operator= (const Presets& presets) {
			for (int p = 0; p < 128 && presets[p].name[0]; p++)
				operator+=(presets[p]);
		}

		void operator=(std::initializer_list<Preset> presets) {
			for (auto preset : presets)
				operator+=(preset);
		}

		template<typename... Values>
		void add(const char* name, const Values... values) {
			items[count].name = name;

			const float preset[] = { values... };
			int nbValues = sizeof...(values);
			for (int p = 0; p < nbValues; p++)
				items[count].values.add(preset[p]);
			count++;
		}
	};

	/// Audio buffer (mono)
	class buffer {
	protected:
		constexpr unsigned int capacity(unsigned int n) {
			// Decrement n to handle the case where n is already a power of 2
			n--;
			n |= n >> 1;
			n |= n >> 2;
			n |= n >> 4;
			n |= n >> 8;
			n |= n >> 16;
			// Increment n to get the next power of 2
			n++;
			return n;
		}
		const unsigned int mask = 0xFFFFFFFF;
		const bool owned = false;
		float* samples;
		signal* ptr;
		signal* end;
	public:
		typedef signal signal;
		const int size;

		buffer(float* buffer, int size)
			: owned(false), samples(buffer), size(size) {
			rewind();
		}

		buffer(float* buffer, int size, float initial)
			: owned(false), samples(buffer), size(size) {
			rewind();
			set(initial);
		}

		buffer(int size = 1, float initial = 0)
			: mask(capacity(size) - 1), owned(true), samples(new float[capacity(size)]), size(size) {
			rewind();
			set(initial);
		}

		buffer(const buffer& buf) : mask(buf.mask), owned(false), samples(buf.samples), size(buf.size) {
			rewind();
		}

		virtual ~buffer() {
			if (owned)
				delete[] samples;
		}

		void attach(const buffer& buffer, int size = 0) {
			samples = buffer.samples;
			rewind();
			end = (signal*)&samples[size];
		}

		void rewind(int offset = 0) {
#ifdef _MSC_VER
			_controlfp_s(nullptr, _DN_FLUSH, _MCW_DN);
#endif
			ptr = (signal*)&samples[offset];
			end = (signal*)&samples[size];
		}

		void clear() {
			memset(samples, 0, sizeof(float) * size);
		}

		void clear(int size) {
			memset(samples, 0, sizeof(float) * (size < buffer::size ? size : buffer::size));
		}

		int offset() const {
			return int((signal*)&samples[0] - ptr);
		}

		void set(float value = 0) {
			if (value == 0)
				clear();
			else for (int s = 0; s < size; s++)
				samples[s] = value;
		}

		signal& operator[](int offset) {
			return *(signal*)&samples[offset & mask]; // owned array can't write beyond allocation
		}

		signal& operator[](unsigned int offset) {
			return *(signal*)&samples[offset & mask]; // owned array can't write beyond allocation
		}

		signal operator[](float offset) {
			return ((const buffer*)this)->operator[](offset);
		}

		signal operator[](float offset) const {
			const float f = floorf(offset);
			const float frac = offset - f;

			const int i = (int)offset;
			const int j = (i == (size - 1)) ? 0 : (i + 1);

			return samples[i] * (1.f - frac) + samples[j] * frac;
		}

		const signal& operator[](int index) const {
			return *(const signal*)&samples[index];
		}

		operator signal& () {
			return *ptr;
		}

		operator const signal& () const {
			return *ptr;
		}

		explicit operator double() const {
			return *ptr;
		}

		bool finished() const {
			return ptr == end;
		}

		signal& operator++(int) {
			return *ptr++;
		}

		signal& operator=(const signal& in) {
			return *ptr = in;
		}

		signal& operator+=(const signal& in) {
			*ptr += in;
			return *this;
		}

		signal& operator*=(const signal& in) {
			*ptr *= in;
			return *this;
		}

		buffer& operator=(const buffer& in) {
			memcpy(samples, in.samples, min(size, in.size) * sizeof(float));
			return *this;
		}

		buffer& operator<<(const signal& in) {
			*ptr = in;
			return *this;
		}

		float* data() { return samples; }
		const float* data() const { return samples; }

		float level() const {
			float level = 0.f;
			for (int s = 0; s < size; s++)
				level += FABS(samples[s]);
			return level / size;
		}

		float rms() const {
			float rms = 0.f;
			for (int s = 0; s < size; s++)
				rms += samples[s] * samples[s];
			return sqrtf(rms / size);
		}
	};

	namespace variable {
		class buffer {
			std::unique_ptr<klang::buffer> ptr;
		public:
			int size = 0;

			buffer(int size = 1, float initial = 0.f) : ptr(new klang::buffer(size, initial)), size(size) {}
			buffer(const klang::buffer& buffer) : ptr(new klang::buffer(buffer.size)), size(buffer.size) { *ptr = buffer; };
			//buffer(klang::buffer* buffer) : size(buffer->size), ptr(new klang::buffer(buffer->data(), buffer->size)) { };
			virtual ~buffer() { ptr.reset(); };

			operator klang::buffer& () { return *ptr; }
			operator const klang::buffer& () const { return *ptr; }
			void resize(int size) {
				if (size != ptr->size)
					ptr = std::unique_ptr<klang::buffer>(new klang::buffer(buffer::size = size));
			}

			void rewind(int offset = 0) { ptr->rewind(offset); }
			void clear() { ptr->clear(); }
			void clear(int size) { ptr->clear(size); }
			int offset() const { return ptr->offset(); }
			void set(float value = 0) { ptr->set(value); }
			signal& operator[](int offset) { return ptr->operator[](offset); }
			signal& operator[](unsigned int offset) { return ptr->operator[](offset); }
			signal operator[](float offset) { return ptr->operator[](offset); }
			signal operator[](float offset) const { return ptr->operator[](offset); }
			const signal& operator[](int index) const { return ptr->operator[](index); }
			operator signal& () { return ptr->operator signal & (); }
			operator const signal& () const { return ptr->operator const signal & (); }
			explicit operator double() const { return ptr->operator double(); }
			bool finished() const { return ptr->finished(); }
			signal& operator++(int) { return ptr->operator++(1); }
			//signal& operator=(const signal& in) { return ptr->operator=(in); }
			//signal& operator+=(const signal& in) { return ptr->operator+=(in); }
			//signal& operator*=(const signal& in) { return ptr->operator*=(in); }

			variable::buffer& operator=(const klang::buffer& in) {
				resize(in.size); *ptr = in; return *this;
			}

			variable::buffer& operator=(const variable::buffer& in) {
				resize(in.size); *ptr = *in.ptr; return *this;
			}

			float* data() { return ptr->data(); }
			const float* data() const { return ptr->data(); }

			float level() const { return ptr->level(); }
			float rms() const { return ptr->rms(); }
		};
	}

	namespace interleaved {
		/** Interleaved frames: L,R,L,R for two channels. Sizes and offsets are frames.
		 * A float-pointer constructor borrows host storage; the size constructor owns
		 * storage rounded up to a power of two. Copies borrow the same storage and
		 * rewind; the original owner must outlive them. Assignment copies audio.
		 * Owned integer indexing wraps at allocated frame capacity, like mono buffer.
		 * Example: interleaved::buffer<2> audio(hostSamples, frameCount);
		 */
		template<int CHANNELS = 2>
		class buffer {
		public:
			using signal = signals<CHANNELS>;
			static_assert(CHANNELS > 0);
			static_assert(std::is_trivially_copyable_v<signal>);
			static_assert(std::is_standard_layout_v<signal>);
			static_assert(sizeof(signal) == sizeof(float) * CHANNELS);
			static_assert(alignof(signal) == alignof(float));
		private:
			static unsigned int capacity(unsigned int size) {
				if (size == 0) return 1;
				--size;
				size |= size >> 1;
				size |= size >> 2;
				size |= size >> 4;
				size |= size >> 8;
				size |= size >> 16;
				return size + 1;
			}
			const unsigned int mask = 0xFFFFFFFF;
			const bool owned = false;
			float* samples;
			signal* ptr;
			signal* end;
		public:
			const int size;
			buffer(float* samples, int size) : samples(samples), size(size) {
				assert(size >= 0 && (samples || size == 0));
				rewind();
			}
			buffer(float* samples, int size, float initial) : buffer(samples, size) {
				set(initial);
			}
			buffer(int size = 1, float initial = 0)
				: mask(capacity(size) - 1), owned(true),
				  samples(reinterpret_cast<float*>(new signal[capacity(size)])), size(size) {
				assert(size >= 0);
				rewind();
				set(initial);
			}
			buffer(const buffer& other)
				: mask(other.mask), samples(other.samples), size(other.size) { rewind(); }
			~buffer() {
				if (owned) delete[] reinterpret_cast<signal*>(samples);
			}
			void rewind(int offset = 0) {
				assert(offset >= 0 && offset <= size);
				ptr = samples ? reinterpret_cast<signal*>(samples) + offset : nullptr;
				end = samples ? reinterpret_cast<signal*>(samples) + size : nullptr;
			}
			int offset() const { return samples ? int(ptr - reinterpret_cast<signal*>(samples)) : 0; }
			void clear() { clear(size); }
			void clear(int count) {
				assert(count >= 0);
				if (count > 0 && size > 0) std::memset(samples, 0, sizeof(signal) * std::min(count, size));
			}
			void set(float value = 0) {
				if (value == 0) clear();
				else for (size_t i = 0; i < size_t(size) * CHANNELS; ++i) samples[i] = value;
			}
			signal& operator[](int index) {
				return reinterpret_cast<signal*>(samples)[static_cast<unsigned int>(index) & mask];
			}
			const signal& operator[](int index) const {
				return reinterpret_cast<const signal*>(samples)[static_cast<unsigned int>(index) & mask];
			}
			signal operator[](float offset) const {
				const float whole = std::floor(offset);
				const float fraction = offset - whole;
				const int i = int(whole), j = i == size - 1 ? 0 : i + 1;
				return (*this)[i] * (1.f - fraction) + (*this)[j] * fraction;
			}
			signal operator[](float offset) { return static_cast<const buffer&>(*this)[offset]; }
			operator signal& () { return *ptr; }
			operator const signal& () const { return *ptr; }
			bool finished() const { return ptr == end; }
			signal& operator++(int) { return *ptr++; }
			signal& operator=(const signal& value) { return *ptr = value; }
			signal& operator+=(const signal& value) { return *ptr += value; }
			signal& operator*=(const signal& value) { return *ptr *= value; }
			buffer& operator=(const buffer& other) {
				if (size > 0 && other.size > 0)
					std::memmove(samples, other.samples, std::min(size, other.size) * sizeof(signal));
				return *this;
			}
			buffer& operator<<(const signal& value) { *ptr = value; return *this; }
			float* data() { return samples; }
			const float* data() const { return samples; }
		};
	}


	struct Graph;
	struct GraphPtr;

	/// Templates supporting common audio functionality
	namespace Generic {

		/// Audio input object
		template<typename SIGNAL>
		struct Input {
			virtual ~Input() {}
			SIGNAL in = { 0.f };

			// retrieve current input
			virtual const SIGNAL& input() const { return in; }

			// feedback input (include pre-processing, if any)
			virtual void operator<<(const SIGNAL& source) { in = source; this->input(); }
			virtual void input(const SIGNAL& source) { in = source; this->input(); }

		protected:
			// preprocess input (default: none)
			virtual void input() {}
		};

		/// Audio output object
		template<typename SIGNAL>
		struct Output {
			SIGNAL out = { 0.f };

			// returns previous output (without processing)
			virtual const SIGNAL& output() const { return out; }

			// pass output to destination (with processing)
			template<typename TYPE, class = decltype(
				std::declval<TYPE&>() = std::declval<SIGNAL&>())>
			TYPE& operator>>(TYPE& destination) { this->process(); return destination = out; }

			// returns output (with processing)
			virtual operator const SIGNAL& () { this->process(); return out; } // return processed output
			virtual operator const SIGNAL& () const { return out; } // return last output

			// arithmetic operations produce copies
			template<typename TYPE> SIGNAL operator+(TYPE& other) { this->process(); return out + SIGNAL(other); }
			template<typename TYPE> SIGNAL operator*(TYPE& other) { this->process(); return out * SIGNAL(other); }
			template<typename TYPE> SIGNAL operator-(TYPE& other) { this->process(); return out - SIGNAL(other); }
			template<typename TYPE> SIGNAL operator/(TYPE& other) { this->process(); return out / SIGNAL(other); }

			void reset() { out = 0; }

		protected:
			// signal processing
			virtual void process() = 0;
		};

		//template<typename TYPE> inline signal operator+(TYPE other, Output& output) { return signal(output) + other; }
		//template<typename TYPE> inline signal operator*(TYPE other, Output& output) { return signal(output) * other; }
		//template<typename TYPE> inline signal operator-(TYPE other, Output& output) { return signal(other) - signal(output); }
		//template<typename TYPE> inline signal operator/(TYPE other, Output& output) { return signal(other) / signal(output); }

		// in-place arithmetic operations (CHECK: can these just be SIGNAL?)
		template<typename SIGNAL> inline SIGNAL operator+(float other, Output<SIGNAL>& output) { return SIGNAL(output) + other; }
		template<typename SIGNAL> inline SIGNAL operator*(float other, Output<SIGNAL>& output) { return SIGNAL(output) * other; }
		template<typename SIGNAL> inline SIGNAL operator-(float other, Output<SIGNAL>& output) { return SIGNAL(other) - SIGNAL(output); }
		template<typename SIGNAL> inline SIGNAL operator/(float other, Output<SIGNAL>& output) { return SIGNAL(other) / SIGNAL(output); }

		// Supply scalar and matching signal temporaries without competing with lvalue arithmetic
		// or Function's existing implicit float conversion. Keep the float DSP path.
		template<typename OBJECT> using OutputSignal = std::decay_t<decltype(std::declval<OBJECT&>().out)>;
		template<typename OBJECT, typename SCALAR> using ScalarOutput = std::enable_if_t<
			(std::is_arithmetic_v<SCALAR> ||
			 (std::is_same_v<std::decay_t<SCALAR>, OutputSignal<OBJECT>> &&
			  !std::is_lvalue_reference_v<SCALAR>)) && !std::is_const_v<OBJECT> &&
			std::is_base_of_v<Output<OutputSignal<OBJECT>>, OBJECT> &&
			!std::is_convertible_v<OBJECT&, float>, OutputSignal<OBJECT>>;

		template<typename OBJECT, typename SCALAR>
		inline ScalarOutput<OBJECT, SCALAR> operator+(OBJECT& output, SCALAR&& other) {
			if constexpr (std::is_arithmetic_v<SCALAR>)
				return OutputSignal<OBJECT>(output) + float(other);
			else
				return OutputSignal<OBJECT>(output) + other;
		}
		template<typename OBJECT, typename SCALAR>
		inline ScalarOutput<OBJECT, SCALAR> operator*(OBJECT& output, SCALAR&& other) {
			if constexpr (std::is_arithmetic_v<SCALAR>)
				return OutputSignal<OBJECT>(output) * float(other);
			else
				return OutputSignal<OBJECT>(output) * other;
		}
		template<typename OBJECT, typename SCALAR>
		inline ScalarOutput<OBJECT, SCALAR> operator-(OBJECT& output, SCALAR&& other) {
			if constexpr (std::is_arithmetic_v<SCALAR>)
				return OutputSignal<OBJECT>(output) - float(other);
			else
				return OutputSignal<OBJECT>(output) - other;
		}
		template<typename OBJECT, typename SCALAR>
		inline ScalarOutput<OBJECT, SCALAR> operator/(OBJECT& output, SCALAR&& other) {
			if constexpr (std::is_arithmetic_v<SCALAR>)
				return OutputSignal<OBJECT>(output) / float(other);
			else
				return OutputSignal<OBJECT>(output) / other;
		}

		//inline signal operator+(Output& other, Output& output) { return signal(output) + signal(other); }
		//inline signal operator*(Output& other, Output& output) { return signal(output) * signal(other); }
		//inline signal operator-(Output& other, Output& output) { return signal(other) - signal(output); }
		//inline signal operator/(Output& other, Output& output) { return signal(other) / signal(output); }

		/// Signal generator object (output only)
		template<typename SIGNAL>
		struct Generator : public Output<SIGNAL> {
			using Output<SIGNAL>::out;

			// inline parameter(s) support
			template<typename... params>
			Output<SIGNAL>& operator()(params&&... p) {
				set(std::forward<params>(p)...); return *this;
			}

			using Output<SIGNAL>::operator>>;
			using Output<SIGNAL>::process;
			operator const SIGNAL& () override { this->process(); return out; } // return processed output
			operator const SIGNAL& () const override { return out; } // return last output

		protected:
			// overrideable parameter setting (up to 8 parameters)
			/// @cond
			virtual void set(param) {};
			virtual void set(relative) {}; // relative alternative
			virtual void set(param, param) {};
			virtual void set(param, relative) {}; // relative alternative
			virtual void set(param, param, param) {};
			virtual void set(param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param) {};
			virtual void set(param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param) {};
			virtual void set(param, param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param, param) {};
			virtual void set(param, param, param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param, param, param) {};
			virtual void set(param, param, param, param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param, param, param, param) {};
			virtual void set(param, param, param, param, param, param, param, relative) {}; // relative alternative
			/// @endcond
		};

		/// Signal modifier object (input-output)
		template<typename SIGNAL>
		struct Modifier : public Input<SIGNAL>, public Output<SIGNAL> {
			using Input<SIGNAL>::in;
			using Output<SIGNAL>::out;

			virtual ~Modifier() {}

			// signal processing (input-output)
			operator const SIGNAL& () override { this->process(); return out; } // return processed output
			operator const SIGNAL& () const override { return out; } // return last output

			using Input<SIGNAL>::input;
			virtual void process() override { out = in; } // default to pass-through

			// inline parameter(s) support
			template<typename... params>
			Modifier<SIGNAL>& operator()(params&&... p) {
				set(std::forward<params>(p)...); return *this;
			}
		protected:
			// overrideable parameter setting (up to 8 parameters)
			/// @cond
			virtual void set(param) {};
			virtual void set(relative) {}; // relative alternative
			virtual void set(param, param) {};
			virtual void set(param, relative) {}; // relative alternative
			virtual void set(param, param, param) {};
			virtual void set(param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param) {};
			virtual void set(param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param) {};
			virtual void set(param, param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param, param) {};
			virtual void set(param, param, param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param, param, param) {};
			virtual void set(param, param, param, param, param, param, relative) {}; // relative alternative
			virtual void set(param, param, param, param, param, param, param, param) {};
			virtual void set(param, param, param, param, param, param, param, relative) {}; // relative alternative
			/// @endcond
		};

		/// Applies a function to a signal (input-output)
		template<typename SIGNAL, typename... Args>
		struct Function : public Generic::Modifier<SIGNAL> {
			virtual ~Function() {}

			using Modifier<SIGNAL>::in;
			using Modifier<SIGNAL>::out;

			operator SIGNAL() {
				if (function)
					return out = evaluate();
				this->process();
				return out;
			};
			operator param() {
				if (function)
					return out = evaluate();
				return out;
			}
			operator float() {
				if (function)
					return out = evaluate();
				return out;
			}

			/// @cond
			// Helper to combine hash values
			template <typename T>
			inline void hash_combine(std::size_t& seed, const T& value) const {
				std::hash<T> hasher;
				seed ^= hasher(value) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
			}

			// Recursive function to hash each element of a tuple
			template <typename Tuple, std::size_t Index = 0>
			std::size_t hash_tuple(const Tuple& tuple) const {
				if constexpr (Index < std::tuple_size<Tuple>::value) {
					std::size_t seed = hash_tuple<Tuple, Index + 1>(tuple);
					hash_combine(seed, std::get<Index>(tuple));
					return seed;
				}
				else {
					return 0;
				}
			}

			operator void* () { return this; }
			uint64_t hash() const { return hash_tuple(tail(inputs)); }
			/// @endcond

			std::function<float(Args...)> function;

			static constexpr unsigned int ARGS = sizeof...(Args);
			unsigned int args() const { return ARGS; }

			std::tuple<Args...> inputs;

			// Helper function to extract the tail of a tuple
			template <typename First, typename... Rest>
			std::tuple<Rest...> tail(const std::tuple<First, Rest...>& t) const {
				return std::apply([](const First&, const Rest&... rest) { return std::make_tuple(rest...); }, t);
			}

			template<typename FunctionPtr>
			Function() : function(nullptr) {}

			template<typename FunctionPtr>
			Function(FunctionPtr function)
				: function(std::forward<FunctionPtr>(function)) {
			}

			template<typename FunctionPtr, typename... OtherArgs>
			Function(FunctionPtr function, OtherArgs... args)
				: function(std::forward<FunctionPtr>(function)) {
				with(args...);
			}

			void input() override {
				std::get<0>(inputs) = in.value;
			}

			// get the first argument
			template <typename First, typename... Rest>
			First& first(First& first, Rest...) { return first; }

			// get the first argument
			template <typename First, typename... Rest>
			const First& first(const First& first, Rest...) const { return first; }

			// Configure callable function's arguments
			template<typename... FuncArgs>
			Function<SIGNAL, Args...>& operator()(const FuncArgs&... args) {

				//// single argument supplied, more than one expected -> use cached inputs or use as input?
	//            if constexpr (ARGS > 1 && sizeof...(FuncArgs) == 1){
	//                //in = first(args...);
	//                std::get<1>(inputs) = in.value;
	//                return *this;
	//            } else

				// Calling: full set of arguments supplied (overwrite live input)
				if constexpr (ARGS == sizeof...(FuncArgs)) {
					in = float(first(args...));
					inputs = std::tuple<Args...>(args...);
					return *this;

					// Streaming: all but first argument supplied (use live input as x)
				}
				else if constexpr (sizeof...(FuncArgs) == (ARGS - 1)) {
					inputs = std::tuple<Args...>(in.value, args...);
					return *this;

					// Invalid: insufficents arguments
				}
				else {
					static_assert(sizeof...(FuncArgs) < (ARGS - 1), "Insufficient arguments: can only omit first argument");
					//in = first(args...);
					//std::get<0>(inputs) = in.value;
					return *this;
				}
			}

			// Configure and call function
			template<typename... FuncArgs>
			const float operator()(const FuncArgs&... args) const {
				signal in = this->in;
				std::tuple<Args...> inputs = this->inputs;

				// configure inputs
				if constexpr (ARGS > 1 && sizeof...(FuncArgs) == 1) {
					in = first(args...);
					std::get<0>(inputs) = in.value;
				}
				else if constexpr (ARGS == sizeof...(FuncArgs)) {
					in = first(args...);
					inputs = std::tuple<Args...>(args...);
				}
				else if constexpr (sizeof...(FuncArgs) == (ARGS - 1)) {
					inputs = std::tuple<Args...>(in.value, args...);
				}
				else {
					in = first(args...);
					std::get<0>(inputs) = in.value;
				}

				// return outputs
				if (function) {
					if constexpr (ARGS > 1)
						return std::apply(function, inputs);
					else
						return function(in);
				}
				else {
					// NOT YET IMPLEMENTED (needs non-const status)
					return out;
				}
			}

			template<typename... FuncArgs>
			Function<SIGNAL, Args...>& with(FuncArgs... args) {
				static_assert(sizeof...(FuncArgs) == (ARGS - 1), "with() arguments must have all but first argument.");
				inputs = std::tuple<Args...>(in.value, args...);

				return *this;
			}

			signal evaluate() const {
				if (!function)
					return 0.f;
				if constexpr (ARGS > 1)
					return std::apply(function, inputs);
				else
					return (signal)function(in);
			}

			virtual void process() override {
				out = evaluate();
			}

			klang::Graph& operator>>(klang::Graph& graph);
			klang::GraphPtr& operator>>(klang::GraphPtr& graph);

			using Generic::Output<SIGNAL>::operator+;
			using Generic::Output<SIGNAL>::operator-;
			using Generic::Output<SIGNAL>::operator*;
			using Generic::Output<SIGNAL>::operator/;
		};

		// deduction guide for functions
		template <typename... Args>
		Function(float(*)(Args...)) -> Function<signal, Args...>;

		template <typename... Args>
		Function() -> Function<signal, Args...>;

		template<typename TYPE, typename SIGNAL, typename... Args> SIGNAL operator+(TYPE& x, Function<SIGNAL, float>& func) { return func + (SIGNAL)x; }
		template<typename TYPE, typename SIGNAL, typename... Args> SIGNAL operator-(TYPE& x, Function<SIGNAL, float>& func) { return -func + (SIGNAL)x; }
		template<typename TYPE, typename SIGNAL, typename... Args> SIGNAL operator*(TYPE& x, Function<SIGNAL, float>& func) { return func * (SIGNAL)x; }
		template<typename TYPE, typename SIGNAL, typename... Args> SIGNAL operator/(TYPE& x, Function<SIGNAL, float>& func) {
			SIGNAL y = (SIGNAL)func;
			return (SIGNAL)x / y;
		}

		/// A line graph plotter
		template<int SIZE>
		struct Graph {
			virtual ~Graph() {};

			size_t capacity() const { return SIZE; }

			struct Series;

			/// A data point
			struct Point {
				double x, y;
				bool valid() const { return !::isnan(x) && !::isinf(x) && !::isnan(y); } // NB: y can be +/- inf

				Series& operator>>(Series& series);
			};

			struct Axis;

			/// Data series
			struct Series : public Array<Point, SIZE + 1>, Input<signal> {
				virtual ~Series() {}

				const void* function = nullptr;
				uint64_t hash = 0;

				using Array = Array<Point, SIZE + 1>;
				using Array::add;
				using Array::count;
				using Array::items;

				void add(double y) {
					add({ (double)Array::size(), y });
				}

				template<typename SIGNAL, typename... Args>
				void plot(const Generic::Function<SIGNAL, Args...>& f, const Axis& x_axis) {
					constexpr int size = SIZE > 1024 ? 1024 : SIZE;

					if (function != (const void*)&f || hash != f.hash()) {
						clear();
						function = (const void*)&f;
						hash = f.hash();
						double x = 0;
						const double dx = x_axis.range() / size;
						for (int i = 0; i <= size; i++) {
							x = x_axis.min + i * dx;
							add({ x, (double)(signal)f(x) });
						}
					}
				}

				template<typename RETURN, typename ARG>
				void plot(RETURN(*f)(ARG), const Axis& x_axis) {
					constexpr int size = SIZE > 1024 ? 1024 : SIZE;

					if (function != (void*)f) {
						clear();
						function = (void*)f;
						hash = 0;
						double x = 0;
						const double dx = x_axis.range() / size;
						for (int i = 0; i <= size; i++) {
							x = x_axis.min + i * dx;
							add({ x, (double)(signal)f((float)x) });
						}
					}
				}

				bool operator==(const Series& in) const {
					if (count != in.count) return false;
					for (unsigned int i = 0; i < count; i++)
						if (items[i].x != in.items[i].x || items[i].y != in.items[i].y)
							return false;
					return true;
				}

				bool operator!=(const Series& in) const {
					return !operator==(in);
				}

				void clear() {
					function = nullptr;
					Array::clear();
				}

				using Input::input;
				void input() override {
					add(in);
				}
			};

			/// Graph axis
			struct Axis {
				double min = 0, max = 0;
				bool valid() const { return max != min; }
				double range() const { return max - min; }
				bool contains(double value) const { return value >= min && value <= max; }
				void clear() { min = max = 0; }

				void from(const Series& series, double Point::* axis) {
					if (!series.count) return;
					int points = 0;
					for (unsigned int p = 0; p < series.count; p++) {
						const Point& pt = series[p];
						if (pt.valid() && !::isinf(pt.*axis)) {
							if (!points || pt.*axis < min) min = pt.*axis;
							if (!points || pt.*axis > max) max = pt.*axis;
							points++;
						}
					}
					if (std::abs(max) < 0.0000000001) max = 0;
					if (std::abs(min) < 0.0000000001) min = 0;
					if (std::abs(max) > 1000000000.0) max = 0;
					if (std::abs(min) > 1000000000.0) min = 0;
					if (min > max) max = min = 0;
				}
			};

			/// Graph axes (x/y)
			struct Axes {
				Axis x, y;
				bool valid() const { return x.valid() && y.valid(); }
				void clear() { x = { 0,0 }; y = { 0,0 }; }
				bool contains(const Point& pt) const { return x.contains(pt.x) && y.contains(pt.y); }
			};

			void clear() {
				dirty = true;
				axes.clear();
				for (int s = 0; s < GRAPH_SERIES; s++)
					data[s].clear();
				data.clear();
			}

			/// @cond
			bool isActive() const {
				if (data.count)
					return true;
				for (int s = 0; s < GRAPH_SERIES; s++)
					if (data[s].count)
						return true;
				return false;
			}
			/// @endcond

			/// Graph data
			struct Data : public Array<Series, GRAPH_SERIES> {
				using Array<Series, GRAPH_SERIES>::items;

				Series* find(void* function) {
					for (int s = 0; s < GRAPH_SERIES; s++)
						if (this->operator[](s).function == function)
							return &items[s];
					return nullptr;
				}
			};

			Graph& operator()(double min, double max) {
				dirty = true;
				axes.x.min = min; axes.x.max = max;
				return *this;
			}

			Graph::Series& operator[](int index) {
				dirty = true;
				return data[index];
			}

			const Graph::Series& operator[](int index) const {
				return data[index];
			}

			Graph& operator()(double x_min, double x_max, double y_min, double y_max) {
				dirty = true;
				axes.x.min = x_min; axes.x.max = x_max;
				axes.y.min = y_min; axes.y.max = y_max;
				return *this;
			}

			operator Series& () {
				dirty = true;
				return data[0];
			}

			/// Plot the given Function
			template<typename SIGNAL, typename... Args>
			void plot(Generic::Function<SIGNAL, Args...>& function) {
				Graph::Series* series = Graph::data.find((void*)function);
				if (!series)
					series = Graph::data.add();
				if (series) {
					dirty = true;
					if (!axes.x.valid())
						axes.x = { -1, 1 };
					series->plot(function, axes.x);
				}
			}

			/// Plot the given function of x
			template<typename TYPE>
			void plot(TYPE(*function)(TYPE)) {
				Graph::Series* series = Graph::data.find((void*)function);
				if (!series)
					series = Graph::data.add();
				if (series) {
					dirty = true;
					if (!axes.x.valid())
						axes.x = { -1, 1 };
					series->plot(function, axes.x);
				}
			}

			/// Plot the given function for x plus additional arguments
			template<typename FUNCTION, typename... VALUES>
			void plot(FUNCTION f, VALUES... values) {
				thread_local static Function fun(f);
				Graph::Series* series = Graph::data.find((void*)fun);
				if (!series)
					series = Graph::data.add();
				if (series) {
					dirty = true;
					if (!axes.x.valid())
						axes.x = { -1, 1 };
					series->plot(fun.with(values...), axes.x);
				}
			}

			/// Add a data point (incrementing x)
			template<typename TYPE>
			void add(TYPE y) { data[0].add(y); dirty = true; }
			/// Add a data point
			void add(const Point pt) { data[0].add(pt); dirty = true; }

			/// Add a data point (incrementing x)
			template<typename TYPE>
			Graph& operator+=(TYPE y) { add(y); return *this; }
			/// Add a data point
			Graph& operator+=(const Point pt) { add(pt); return *this; }

			/// Plot the given function of x
			template<typename TYPE>
			Graph& operator=(TYPE(*function)(TYPE)) {
				plot(function);
				return *this;
			}

			/// Plot the given data points
			Graph& operator=(std::initializer_list<Point> values) {
				clear(); return operator+=(values);
			}

			/// Plot the given data points
			Graph& operator+=(std::initializer_list<Point> values) {
				for (const auto& value : values)
					add(value);
				return *this;
			}

			/// Plot the given function for x plus additional arguments
			template<typename... Args> Graph& operator<<(Function<Args...>& function) {
				plot(function.with());
				return *this;
			}

			template<typename TYPE> Graph& operator<<(TYPE& in) { add(in); return *this; } // with processing
			template<typename TYPE> Graph& operator<<(const TYPE& in) { add(in); return *this; } // without/after processing

			// returns the user-defined axes
			const Axes& getAxes() const { return axes; }

			// calculates axes based on data
			void getAxes(Axes& axes) const {
				if (!axes.x.valid()) {
					axes.x.clear();
					for (int s = 0; s < GRAPH_SERIES; s++)
						axes.x.from(data[s], &Point::x);
					if (!axes.y.valid() && axes.y.max != 0)
						axes.y.min = 0;
				}
				if (!axes.y.valid()) {
					axes.y.clear();
					for (int s = 0; s < GRAPH_SERIES; s++)
						axes.y.from(data[s], &Point::y);
					if (!axes.y.valid() && axes.y.max != 0)
						axes.y.min = 0;
				}
			}

			const Data& getData() const { return data; }
			bool isDirty() const { return dirty; }
			void setDirty(bool dirty) { Graph::dirty = dirty; }

			void truncate(unsigned int count) {
				if (count < data.count)
					data.count = count;

				for (int s = 0; s < GRAPH_SERIES; s++)
					if (count < data[s].count)
						data[s].count = count;
			}

		protected:
			Axes axes;
			Data data;
			bool dirty = false;
		};

		template<int SIZE>
		inline typename Graph<SIZE>::Series& Graph<SIZE>::Point::operator>>(Graph<SIZE>::Series& series) {
			series.add(*this);
			return series;
		}

		/// Audio oscillator object (output)
		template<typename SIGNAL>
		struct Oscillator : public Generator<SIGNAL> {
		protected:
			Phase increment;				// phase increment (per sample, in seconds or samples)
			Phase position = 0;				// phase position (in radians or wavetable size)
		public:
			Frequency frequency = 1000.f;	// fundamental frequency of oscillator (in Hz)
			Phase offset = 0;				// phase offset (in radians - e.g. for modulation)

			virtual ~Oscillator() {}
			virtual void reset() { position = 0; }

			using Generator<SIGNAL>::set;
			virtual void set(param frequency) {
				Oscillator::frequency = frequency;
				increment = frequency * 2.f * pi.f / fs;
			}

			virtual void set(param frequency, param phase) {
				position = phase;
				set(frequency);
			}

			virtual void set(param frequency, relative phase) {
				set(frequency);
				set(phase);
			}

			virtual void set(relative phase) {
				offset = phase * (2 * pi);
			}
		};
	}

	/// Audio input object (mono)
	struct Input : Generic::Input<signal> {};
	/// Audio output object (mono)
	struct Output : Generic::Output<signal> {};
	/// Signal generator object (mono)
	struct Generator : Generic::Generator<signal> {};
	/// Signal modifier object (mono input-output)
	struct Modifier : public Generic::Modifier<signal> {};
	/// Audio oscillator object  (mono output)
	struct Oscillator : Generic::Oscillator<signal> {};

	/// @cond
	template <typename TYPE, typename SIGNAL>
	using GeneratorOrModifier = typename std::conditional<std::is_base_of<Generator, TYPE>::value, Generic::Generator<SIGNAL>,
		typename std::conditional<std::is_base_of<Modifier, TYPE>::value, Generic::Modifier<SIGNAL>, void>::type>::type;
	/// @endcond

	/// A parallel bank of multiple audio objects
	template<typename TYPE, int COUNT>
	struct Bank : public GeneratorOrModifier<TYPE, signals<COUNT>> {
		using GeneratorOrModifier<TYPE, signals<COUNT>>::in;
		using GeneratorOrModifier<TYPE, signals<COUNT>>::out;
		using GeneratorOrModifier<TYPE, signals<COUNT>>::operator>>;

		TYPE items[COUNT];

		TYPE& operator[](int index) { return items[index]; }
		const TYPE& operator[](int index) const { return items[index]; }

		template<typename... Args>
		void set(Args... args) {
			for (int n = 0; n < COUNT; n++)
				items[n].set(args...);
		}

		void input() override {
			for (int n = 0; n < COUNT; n++)
				in[n] >> items[n];
		}

		void process() override {
			for (int n = 0; n < COUNT; n++)
				items[n] >> out[n];
		}

		/// Return the sum of the cached parallel outputs.
		signal sum() const { return out.sum(); }

		/// Return the Bank's default mono reduction: the sum of its parallel outputs.
		signal mono() const { return sum(); }

		/// Process every item once and route their summed output to mono.
		signal& operator>>(signal& destination) {
			process();
			return destination = mono();
		}
	};

	/// Applies a function to a signal (input-output)
	template<typename... Args>
	struct Function : public Generic::Function<signal, Args...> {

		//static float Identity(float x) { return x; }

		//Function() : Generic::Function<signal, float>([](float x) -> float { return x; }) { }

		Function() : Generic::Function<signal, Args...>(nullptr) {}

		Function(std::function<float(Args...)> function) : Generic::Function<signal, Args...>(function) {}

		using Generic::Function<signal, Args...>::operator>>;
	};

	/// A line graph plotter
	struct Graph : public Generic::Graph<GRAPH_SIZE> {
		using Generic::Graph<GRAPH_SIZE>::operator=;
		using Generic::Graph<GRAPH_SIZE>::plot;

		/// Plot the given function for x plus additional arguments
		template<typename... Args> Graph& operator<<(Function<Args...>& function) {
			plot(function.with());
			return *this;
		}
	};

	/// @cond
	struct GraphPtr {
		std::unique_ptr<Graph> ptr;

		void init() {
			if (ptr.get() == nullptr)
				ptr = std::make_unique<Graph>();
		}

		Graph* operator->() { init(); return (klang::Graph*)ptr.get(); }
		operator Graph* () { init(); return (klang::Graph*)ptr.get(); }
		operator Graph& () { init(); return *(klang::Graph*)ptr.get(); }

		void clear() { init(); ptr->clear(); }
		bool isActive() const { return ptr ? ptr->isActive() : false; }

		Graph& operator()(double min, double max) { init(); return (Graph&)ptr->operator()(min, max); }

		Graph::Series& operator[](int index) { init(); return ptr->operator[](index); }
		const Graph::Series& operator[](int index) const { static const Graph::Series none = Graph::Series(); return ptr ? ptr->operator[](index) : none; }

		Graph& operator()(double x_min, double x_max, double y_min, double y_max) { init(); return (Graph&)ptr->operator()(x_min, x_max, y_min, y_max); }

		operator Graph::Series& () { init(); return ptr->operator Graph::Series & (); }

		template<typename SIGNAL, typename... Args>
		void plot(Generic::Function<SIGNAL, Args...>& function) { init(); ((Graph*)(ptr.get()))->plot(function); }

		template<typename TYPE>
		void plot(TYPE(*function)(TYPE)) { init(); ((Graph*)(ptr.get()))->plot(function); }

		template<typename FUNCTION, typename... VALUES>
		void plot(FUNCTION f, VALUES... values) { init(); ((Graph*)(ptr.get()))->plot(f, values...); }

		template<typename TYPE> void add(TYPE y) { init(); ptr->add(y); }
		void add(const Graph::Point pt) { init(); ptr->add(pt); }

		template<typename TYPE> Graph& operator+=(TYPE y) { init(); return ptr->operator+=(y); }
		Graph& operator+=(const Graph::Point pt) { init(); return (Graph&)ptr->operator+=(pt); }

		template<typename TYPE> Graph& operator=(TYPE(*function)(TYPE)) { init(); return (Graph&)ptr->operator=(function); }

		Graph& operator=(std::initializer_list<Graph::Point> values) { init(); return (Graph&)ptr->operator=(values); }
		Graph& operator+=(std::initializer_list<Graph::Point> values) { init(); return (Graph&)ptr->operator+=(values); }

		template<typename... Args> Graph& operator<<(Generic::Function<Args...>& function) { plot(function.with()); return *this; }
		template<typename TYPE> Graph& operator<<(TYPE& in) { add(in); return *this; } // with processing
		template<typename TYPE> Graph& operator<<(const TYPE& in) { add(in); return *this; } // without/after processing

		const Graph::Axes& getAxes() const { static const Graph::Axes none; return ptr ? ptr->getAxes() : none; }
		void getAxes(Graph::Axes& axes) { init(); ptr->getAxes(axes); }

		const Graph::Data& getData() { init(); return ptr->getData(); }
		bool isDirty() const { return ptr ? ptr->isDirty() : false; }
		void setDirty(bool dirty) { if (ptr) ptr->setDirty(dirty); }

		void truncate(unsigned int count) { init(); ptr->truncate(count); }
	};
	/// @endcond



	// deduction guide for functions
	template <typename... Args>
	Function(float(*)(Args...)) -> Function<Args...>;

	//// deduction guide for functions
	//Function() -> Function<float>;

	THREAD_LOCAL static GraphPtr graph;

	template<typename SIGNAL, typename... Args>
	inline GraphPtr& Generic::Function<SIGNAL, Args...>::operator>>(klang::GraphPtr& graph) {
		graph.plot(*this);
		return graph;
	}

	inline static GraphPtr& operator>>(UnaryFunction& function, klang::GraphPtr& graph) {
		graph->plot(static_cast<float(*)(float)>(function));
		return graph;
	}

	template<typename TYPE>
	static GraphPtr& operator>>(TYPE(*function)(TYPE), klang::GraphPtr& graph) {
		graph->plot(function);
		return graph;
	}

	template<typename SIGNAL, typename... Args>
	inline Graph& Generic::Function<SIGNAL, Args...>::operator>>(klang::Graph& graph) {
		graph.plot(*this);
		return graph;
	}

	inline static Graph& operator>>(UnaryFunction& function, Graph& graph) {
		graph.plot(static_cast<float(*)(float)>(function));
		return graph;
	}

	template<typename TYPE>
	static Graph& operator>>(TYPE(*function)(TYPE), Graph& graph) {
		graph.plot(function);
		return graph;
	}

	// syntax equivalence: a = b is the same as b >> a
	inline signal& signal::operator=(Output& b) {
		b >> *this;
		return *this;
	}

	// supports summing of multiple outputs
	inline signal& signal::operator+=(Output& in) { // e.g. out += osc;
		value += signal(in);
		return *this;
	}

	// Extend common standard unary maths overload sets for Klang wrapper types.
    /// Flow an audio output through a float unary stage, evaluating it once.
    template<class OUTPUT, std::enable_if_t<
        std::is_base_of_v<Generic::Output<signal>,OUTPUT>,int> = 0>
    inline signal operator>>(OUTPUT& source, UnaryFunction& function) {
        signal value = source;
        return function(value);
    }

	/// Return the C++ remainder for integers and the floating-point remainder otherwise.
	template<typename LEFT, typename RIGHT, std::enable_if_t<
		std::is_arithmetic_v<LEFT> && std::is_arithmetic_v<RIGHT>, int> = 0>
	inline auto mod(LEFT left, RIGHT right) {
		if constexpr (std::is_integral_v<LEFT> && std::is_integral_v<RIGHT>)
			return left % right;
		else {
			using Float = std::conditional_t<
				std::is_same_v<LEFT, long double> || std::is_same_v<RIGHT, long double>, long double,
				std::conditional_t<std::is_same_v<LEFT, double> || std::is_same_v<RIGHT, double>, double, float>>;
			return std::fmod(Float(left), Float(right));
		}
	}


// Shared numeric, parameter-inlet and math-stage implementation.
namespace detail {
    template<class T>
    inline constexpr bool is_control_v =
        std::is_same_v<std::decay_t<T>, Control> ||
        std::is_same_v<std::decay_t<T>, ControlMap>;

    /// Arithmetic values, signal subclasses and controls support scalar snapshots.
    template<class T>
    inline constexpr bool is_math_value_v = std::is_arithmetic_v<std::decay_t<T>> ||
        std::is_base_of_v<signal, std::decay_t<T>> ||
        std::is_same_v<std::decay_t<T>, constant> ||
        is_control_v<T>;

    template<class... Values>
    inline constexpr bool are_math_values_v = (is_math_value_v<Values> && ...);

    template<class... Values>
    inline constexpr bool has_control_v = (is_control_v<Values> || ...);

    /// Read one float without advancing a control, generator, or function.
    template<class T, std::enable_if_t<is_math_value_v<T>, int> = 0>
    inline float numeric_snapshot(const T& value) { return float(value); }

    template<class TARGET, class VALUE, class = void>
    struct has_native_template_inlet : std::false_type {};

    template<class TARGET, class VALUE>
    struct has_native_template_inlet<TARGET, VALUE, std::void_t<decltype(
        std::declval<TARGET&>().template operator<< <>(std::declval<VALUE>()))>>
        : std::true_type {};

    template<class TARGET>
    using param_inlet_result = decltype(std::declval<TARGET&>().operator<<(std::declval<param>()));

    template<class TARGET, class = void>
    struct has_param_inlet : std::false_type {};

    template<class TARGET>
    struct has_param_inlet<TARGET, std::void_t<decltype(
        static_cast<param_inlet_result<TARGET> (TARGET::*)(param)>(&TARGET::operator<<))>>
        : std::true_type {};

    template<class TARGET, class VALUE>
    using route_param_inlet = std::conjunction<
        std::is_convertible<VALUE, param>,
        std::negation<std::is_same<std::decay_t<VALUE>, param>>,
        std::negation<has_native_template_inlet<TARGET, VALUE>>,
        has_param_inlet<TARGET>>;

    // Function objects retain the float boundaries of the existing math adapters.
    #define KLANG_BINARY_OPERATION(function, evaluate) \
        struct function##_operation { \
            float operator()(float left, float right) const { \
                return float(evaluate(left, right)); \
            } \
        };

    #define KLANG_TERNARY_OPERATION(function, evaluate) \
        struct function##_operation { \
            float operator()(float left, float middle, float right) const { \
                return float(evaluate(left, middle, right)); \
            } \
        };

    KLANG_BINARY_OPERATION(min, std::min)
    KLANG_BINARY_OPERATION(max, std::max)
    KLANG_BINARY_OPERATION(pow, std::pow)
    KLANG_BINARY_OPERATION(atan2, std::atan2)
    KLANG_BINARY_OPERATION(hypot, std::hypot)
    KLANG_BINARY_OPERATION(fmod, std::fmod)
    KLANG_BINARY_OPERATION(remainder, std::remainder)
    KLANG_BINARY_OPERATION(copysign, std::copysign)
    KLANG_BINARY_OPERATION(fdim, std::fdim)
    KLANG_BINARY_OPERATION(mod, klang::mod)
    KLANG_TERNARY_OPERATION(clamp, std::clamp)

    #undef KLANG_BINARY_OPERATION
    #undef KLANG_TERNARY_OPERATION

    /// A stateless binary maths operation with its right argument bound for signal flow.
    template<class OPERATION>
    struct BinaryMath {
        float right;
    };

    /// A stateless ternary maths operation with its final two arguments bound for signal flow.
    template<class OPERATION>
    struct TernaryMath {
        float middle, right;
    };

    template<class OPERATION>
    inline signal operator>>(signal left, const BinaryMath<OPERATION>& stage) {
        return OPERATION{}(float(left), stage.right);
    }

    template<class OPERATION>
    inline signal operator>>(signal left, const TernaryMath<OPERATION>& stage) {
        return OPERATION{}(float(left), stage.middle, stage.right);
    }

    struct live_power { Generic::Output<signal>& exponent; };
    inline signal operator>>(signal base, live_power stage) {
        signal exponent = stage.exponent;
        return pow_operation{}(float(base), float(exponent));
    }

    /// Route values to parameter inlets while preserving native template sinks.
    template<class TARGET, class VALUE, std::enable_if_t<
        detail::route_param_inlet<TARGET, VALUE&&>::value, int> = 0>
    inline auto operator<<(TARGET& target, VALUE&& value)
        -> decltype(target.operator<<(std::forward<VALUE>(value))) {
        return target.operator<<(std::forward<VALUE>(value));
    }

    template<class SOURCE, class DESTINATION>
    auto flow_destination(std::true_type)
        -> decltype(std::declval<DESTINATION&>().input(std::declval<SOURCE>()));

    template<class SOURCE, class DESTINATION>
    auto flow_destination(std::false_type)
        -> decltype(std::declval<DESTINATION&>() << std::declval<SOURCE>());
}

using detail::operator<<;

// Extend a scalar unary function with the Klang value and signal-flow interface.
#define KLANG_UNARY_ADAPTER(function, evaluate) \
    inline signal function(signal input) { return evaluate(input.value); } \
    template<class Input, std::enable_if_t<detail::is_control_v<Input>, int> = 0> \
    inline signal function(const Input& input) { \
        return evaluate(detail::numeric_snapshot(input)); \
    }

// Shared adapters only participate when a control is present. Existing scalar,
// signal, unit-wrapper, Output and Function overloads retain their own dispatch.
#define KLANG_CONTROL_BINARY_MATH(function) \
    template<class Right, std::enable_if_t<detail::is_control_v<Right>, int> = 0> \
    inline detail::BinaryMath<detail::function##_operation> function(const Right& right) { \
        return {detail::numeric_snapshot(right)}; \
    } \
    template<class Left, class Right, std::enable_if_t< \
        detail::are_math_values_v<Left, Right> && \
        detail::has_control_v<Left, Right>, int> = 0> \
    inline signal function(const Left& left, const Right& right) { \
        return detail::function##_operation{}(detail::numeric_snapshot(left), \
                                              detail::numeric_snapshot(right)); \
    } \
    inline signal function(const Control& left, const Control& right) { \
        return detail::function##_operation{}(detail::numeric_snapshot(left), \
                                              detail::numeric_snapshot(right)); \
    } \
    inline signal function(const ControlMap& left, const ControlMap& right) { \
        return detail::function##_operation{}(detail::numeric_snapshot(left), \
                                              detail::numeric_snapshot(right)); \
    }

// Standard min/max require matching types; promote mixed arithmetic arguments.
#define KLANG_MIXED_ARITHMETIC_MATH(function) \
    template<class Left, class Right, std::enable_if_t< \
        std::is_arithmetic_v<Left> && std::is_arithmetic_v<Right> && \
        !std::is_same_v<Left, Right>, int> = 0> \
    inline auto function(Left left, Right right) { \
        using Value = std::common_type_t<Left, Right>; \
        return std::function(Value(left), Value(right)); \
    }

// std::clamp's same-type template otherwise wins over the mixed-type adapter.
// Two non-template bridges make the numeric rule apply equally to const controls.
#define KLANG_CONTROL_TERNARY_MATH(function) \
    template<class Middle, class Right, std::enable_if_t< \
        detail::are_math_values_v<Middle, Right> && \
        detail::has_control_v<Middle, Right>, int> = 0> \
    inline detail::TernaryMath<detail::function##_operation> function( \
        const Middle& middle, const Right& right) { \
        return {detail::numeric_snapshot(middle), detail::numeric_snapshot(right)}; \
    } \
    template<class Left, class Middle, class Right, std::enable_if_t< \
        detail::are_math_values_v<Left, Middle, Right> && \
        detail::has_control_v<Left, Middle, Right>, int> = 0> \
    inline signal function(const Left& left, const Middle& middle, const Right& right) { \
        return detail::function##_operation{}(detail::numeric_snapshot(left), \
            detail::numeric_snapshot(middle), detail::numeric_snapshot(right)); \
    } \
    inline signal function(const Control& left, const Control& middle, const Control& right) { \
        return detail::function##_operation{}(detail::numeric_snapshot(left), \
            detail::numeric_snapshot(middle), detail::numeric_snapshot(right)); \
    } \
    inline signal function(const ControlMap& left, const ControlMap& middle, const ControlMap& right) { \
        return detail::function##_operation{}(detail::numeric_snapshot(left), \
            detail::numeric_snapshot(middle), detail::numeric_snapshot(right)); \
    }

#define KLANG_UNARY_MATH(function) \
	using std::function; \
	KLANG_UNARY_ADAPTER(function, std::function)

	KLANG_UNARY_MATH(abs)
	KLANG_UNARY_MATH(sqrt)
	KLANG_UNARY_MATH(cbrt)
	KLANG_UNARY_MATH(sin)
	KLANG_UNARY_MATH(cos)
	KLANG_UNARY_MATH(tan)
	KLANG_UNARY_MATH(asin)
	KLANG_UNARY_MATH(acos)
	KLANG_UNARY_MATH(atan)
	KLANG_UNARY_MATH(sinh)
	KLANG_UNARY_MATH(cosh)
	KLANG_UNARY_MATH(tanh)
	KLANG_UNARY_MATH(asinh)
	KLANG_UNARY_MATH(acosh)
	KLANG_UNARY_MATH(atanh)
	KLANG_UNARY_MATH(exp)
	KLANG_UNARY_MATH(exp2)
	KLANG_UNARY_MATH(expm1)
	KLANG_UNARY_MATH(log)
	KLANG_UNARY_MATH(log2)
	KLANG_UNARY_MATH(log10)
	KLANG_UNARY_MATH(log1p)
	KLANG_UNARY_MATH(floor)
	KLANG_UNARY_MATH(ceil)
	KLANG_UNARY_MATH(trunc)
	KLANG_UNARY_MATH(round)
	KLANG_UNARY_MATH(erf)
	KLANG_UNARY_MATH(erfc)

	/// Alias for trunc, including signal-flow use.
	inline float truncate(float input) { return std::trunc(input); }
	template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
	inline auto truncate(TYPE input) { return std::trunc(input); }
	KLANG_UNARY_ADAPTER(truncate, std::trunc)

#undef KLANG_UNARY_MATH


	// Extend standard binary maths with direct signal overloads and function(right) flow stages.
#define KLANG_BINARY_MATH(function) \
	template<typename RIGHT, std::enable_if_t<std::is_arithmetic_v<RIGHT>, int> = 0> \
	inline detail::BinaryMath<detail::function##_operation> function(RIGHT right) { \
		return {float(right)}; \
	} \
	inline detail::BinaryMath<detail::function##_operation> function(signal right) { \
		return {right.value}; \
	} \
	inline signal function(signal left, signal right) { \
		return detail::function##_operation{}(float(left), float(right)); \
	} \
	template<typename RIGHT, std::enable_if_t<std::is_arithmetic_v<RIGHT>, int> = 0> \
	inline signal function(signal left, RIGHT right) { \
		return detail::function##_operation{}(float(left), float(right)); \
	} \
	template<typename LEFT, std::enable_if_t<std::is_arithmetic_v<LEFT>, int> = 0> \
	inline signal function(LEFT left, signal right) { \
		return detail::function##_operation{}(float(left), float(right)); \
	} \
	KLANG_CONTROL_BINARY_MATH(function)

	// Keep ordinary scalar calls visible after adding the Klang overloads below.
	using std::pow;
	using std::atan2;
	using std::hypot;
	using std::fmod;
	using std::remainder;
	using std::copysign;
	using std::fdim;
	using std::clamp;

	// Extend standard ternary maths with direct signal overloads and function(middle,right) flow stages.
#define KLANG_TERNARY_MATH(function) \
	template<typename MIDDLE, typename RIGHT, \
		std::enable_if_t<std::is_arithmetic_v<MIDDLE> && std::is_arithmetic_v<RIGHT>, int> = 0> \
	inline detail::TernaryMath<detail::function##_operation> function(MIDDLE middle, RIGHT right) { \
		return {float(middle), float(right)}; \
	} \
	inline signal function(signal left, signal middle, signal right) { \
		return detail::function##_operation{}(float(left), float(middle), float(right)); \
	} \
	template<typename MIDDLE, typename RIGHT, \
		std::enable_if_t<std::is_arithmetic_v<MIDDLE> && std::is_arithmetic_v<RIGHT>, int> = 0> \
	inline signal function(signal left, MIDDLE middle, RIGHT right) { \
		return detail::function##_operation{}(float(left), float(middle), float(right)); \
	} \
	KLANG_CONTROL_TERNARY_MATH(function)

	KLANG_BINARY_MATH(min)
	KLANG_BINARY_MATH(max)
	KLANG_MIXED_ARITHMETIC_MATH(min)
	KLANG_MIXED_ARITHMETIC_MATH(max)
	KLANG_BINARY_MATH(pow)
	KLANG_BINARY_MATH(atan2)
	KLANG_BINARY_MATH(hypot)
	KLANG_BINARY_MATH(fmod)
	KLANG_BINARY_MATH(remainder)
	KLANG_BINARY_MATH(copysign)
	KLANG_BINARY_MATH(fdim)
	KLANG_TERNARY_MATH(clamp)

	/// Alias clamp as clip for signal-flow terminology.
	template<typename... ARGS>
	inline auto clip(ARGS&&... args) -> decltype(clamp(std::forward<ARGS>(args)...)) {
		return clamp(std::forward<ARGS>(args)...);
	}


	KLANG_BINARY_MATH(mod)

#undef KLANG_MIXED_ARITHMETIC_MATH
#undef KLANG_CONTROL_BINARY_MATH
#undef KLANG_CONTROL_TERNARY_MATH
#undef KLANG_BINARY_MATH
#undef KLANG_TERNARY_MATH

	/// Stateless square and cube functions preserve Klang signals in audio expressions.
	template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
	inline TYPE sqr(TYPE input) { return input * input; }
	template<typename TYPE, std::enable_if_t<std::is_arithmetic_v<TYPE>, int> = 0>
	inline TYPE cube(TYPE input) { return input * input * input; }

	KLANG_UNARY_ADAPTER(sqr, klang::sqr)
	KLANG_UNARY_ADAPTER(cube, klang::cube)

#undef KLANG_UNARY_ADAPTER

	/// Debug text output
	struct Console : public Text<16384> {
		static std::mutex _lock;
		THREAD_LOCAL static Text<16384> last;
		int length = 0;

		void clear() {
			length = 0;
			string[0] = 0;
		}

		Console& operator=(const char* in) {
			std::lock_guard<std::mutex> lock(_lock);
			length = std::min(capacity(), (int)strlen(in));
			memcpy(string, in, length);
			string[length] = 0;
			return *this;
		}

		Console& operator=(const Console& in) {
			std::lock_guard<std::mutex> lock(_lock);
			length = std::min(capacity(), in.length);
			memcpy(string, in.string, length);
			string[length] = 0;
			return *this;
		}

		Console& operator+=(const char* in) {
			std::lock_guard<std::mutex> lock(_lock);
			const int len = std::max(0, std::min(capacity() - length, (int)strlen(in)));
			memcpy(&string[length], in, len);
			length += len;
			string[length] = 0;
			memcpy(&last, in, len);
			last.string[len] = 0;
			return *this;
		}

		bool hasText() const {
			return length != 0;
		}

		int getText(char* buffer) {
			//if (!length) return 0;
			std::lock_guard<std::mutex> lock(_lock);
			const int _length = length;
			memcpy(buffer, string, length);
			buffer[length] = 0; // null terminator
			clear();
			return _length;
		}
	};

	inline THREAD_LOCAL Text<16384> Console::last;

#if HAS_KLANG_DEBUG
#define PROFILE(func, ...) debug.print("%-16s = %fns\n", #func "(" #__VA_ARGS__ ")", debug.profile(1000, func, __VA_ARGS__));
#else
#define PROFILE(func, ...) ((void)0);
#endif

	/// The Klang debug interface
	struct Debug : Input {

		/// Audio buffer for debug output
		struct Buffer : private buffer {
			using buffer::clear;
			using buffer::rewind;
#if HAS_KLANG_DEBUG
			using buffer::operator++;
#else
			// Keep direct cursor calls valid without advancing beyond storage.
			signal& operator++(int) { return *ptr; }
#endif
			using buffer::operator signal&;

			Buffer() : buffer(16384) {}

			enum Content {
				Empty = 0,
				Notes = 1,
				Effect = 2,
				Synth = 3,
			} content = Empty;

			/*		void attach(float* buffer, int size) {
						Debug::buffer = new klang::buffer(buffer, size);
					}

					void detach() {
						klang::buffer* tmp = buffer;
						buffer = nullptr;
						delete tmp;
					}*/

			bool active = false;
			int used = 0;

			const float* get() {
#if HAS_KLANG_DEBUG
				if (active) {
					active = false;
					return data();
				}
				else {
					return nullptr;
				}
#else
				return nullptr;
#endif
			}

			Buffer& operator+=(const signal in) {
#if HAS_KLANG_DEBUG
				active = true;
				buffer::operator+=(in);
				return *this;
#else
				return *this;
#endif
			}

			template<typename TYPE>
			Buffer& operator+=(TYPE& in) {
#if HAS_KLANG_DEBUG
				active = true;
				buffer::operator+=(in);
				return *this;
#else
				return *this;
#endif
			}

			signal& operator>>(signal& destination) const {
#if HAS_KLANG_DEBUG
				destination << *ptr;
				return destination;
#else
				destination = 0;
				return destination;
#endif
			}

			operator const signal& () const {
#if HAS_KLANG_DEBUG
				return *ptr;
#else
				static const signal silence = 0;
				return silence;
#endif
			}
		};

		THREAD_LOCAL static Buffer buffer; // support multiple threads/instances

		/// Debug console output
		Console console;

		template <typename Func, typename... Args>
		inline static double profile(Func func, Args... args) {
#if HAS_KLANG_DEBUG
			using namespace std::chrono;

			auto start = high_resolution_clock::now();
			func(args...);
			auto end = high_resolution_clock::now();

			auto duration = duration_cast<nanoseconds>(end - start).count();
			return (double)duration;
#else
			return 0;
#endif
		}

		template <typename Func, typename... Args>
		inline static double profile(int times, Func func, Args... args) {
#if HAS_KLANG_DEBUG
			double sum = 0;
			while (times--) {
				sum += profile(func, args...);
			}
			return sum / 1000000.0;
#else
			return 0;
#endif
		}

		/// @cond
		struct Session {
			Session(float*, int size, Buffer::Content content) {
#if HAS_KLANG_DEBUG
				//if (buffer) {
					//debug.attach(buffer, size);
				if (buffer.content != Buffer::Notes)
					buffer.clear(size);
				buffer.content = content;
				buffer.rewind();
				//}
#else

#endif
			}
			~Session() {
				//debug.detach();
			}

			bool hasAudio() const {
#if HAS_KLANG_DEBUG
				return buffer.active;
#else
				return false;
#endif
			}
			const float* getAudio() const {
#if HAS_KLANG_DEBUG
				return buffer.get();
#else
				return nullptr;
#endif
			}
		};
		/// @endcond

		void print(const char* format, ...) {
#if HAS_KLANG_DEBUG
			if (console.length < 10000) {
				THREAD_LOCAL static char string[1024] = { 0 };
				string[0] = 0;
				va_list args;                     // Initialize the variadic argument list
				va_start(args, format);           // Start variadic argument processing
				vsnprintf(string, 1024, format, args);  // Safely format the string into the buffer
				va_end(args);                     // Clean up the variadic argument list
				console += string;
			}
#else

#endif
		}

		void printOnce(const char* format, ...) {
#if HAS_KLANG_DEBUG
			if (console.length < 1024) {
				THREAD_LOCAL static char string[1024] = { 0 };
				string[0] = 0;
				va_list args;                     // Initialize the variadic argument list
				va_start(args, format);           // Start variadic argument processing
				vsnprintf(string, 1024, format, args);  // Safely format the string into the buffer
				va_end(args);                     // Clean up the variadic argument list

				if (console.last != string)
					console += string;
			}
#else

#endif
		}

		bool hasText() const {
#if HAS_KLANG_DEBUG
			return console.hasText();
#else
			return false;
#endif
		}

		int getText(char* buffer) {
#if HAS_KLANG_DEBUG
			return console.getText(buffer);
#else
			if (buffer) buffer[0] = 0;
			return 0;
#endif
		}

		operator const signal& () const {
#if HAS_KLANG_DEBUG
			return buffer.operator const klang::signal & ();
#else
			return passthrough();
#endif
		}

		using Input::input;
#if !HAS_KLANG_DEBUG
		// Keep inline debug taps transparent without touching shared Input::in.
		static signal& passthrough() {
			static thread_local signal value = 0;
			return value;
		}
		void input(const signal& value) override { passthrough() = value; }
		void operator<<(const signal& value) override { passthrough() = value; }
#endif
		void input() override {
#if HAS_KLANG_DEBUG
			buffer += in;
#else

#endif
		}
	};

	//inline static Debug::Buffer& operator>>(const signal source, Debug& debug) {
	//	return debug.buffer += source;
	//}

	//template<typename TYPE>
	//inline static Debug::Buffer& operator>>(TYPE& source, Debug& debug) {
	//	return debug.buffer += source;
	//}

	static Debug debug;
	inline THREAD_LOCAL Debug::Buffer Debug::buffer; //
	inline std::mutex Console::_lock;

	/// @cond
	template <typename TYPE>
	struct Result {
		TYPE* y = nullptr;
		int i = 0;
		TYPE sum = 0;

		Result(TYPE* array, int index) : y(&array[index]), i(index) {}

		TYPE& operator[](int index) {
			return *(y + index);
		}

		operator TYPE const () { return *y; }

		Result& operator=(const TYPE& in) {
			*y = in;
			return *this;
		}

		TYPE& operator++(int) { i++; return *++y; }
	};
	/// @endcond

	/// Lookup table object
	template<typename TYPE, int SIZE>
	struct Table : public Array<TYPE, SIZE> {
		typedef Array<TYPE, SIZE> Array;
		typedef Result<TYPE> Result;

		using Array::add;

		/// Construct and fill a table from a value-returning or Result-writing callable.
		template<typename FUNCTION, std::enable_if_t<
			std::is_invocable_r_v<TYPE, FUNCTION&, TYPE> ||
			std::is_invocable_v<FUNCTION&, TYPE, Result&>, int> = 0>
		Table(FUNCTION function) {
			Array::count = SIZE;
			Result result(Array::items, 0);
			for (int x = 0; x < SIZE; x++)
				if constexpr (std::is_invocable_r_v<TYPE, FUNCTION&, TYPE>)
					Array::items[x] = function((TYPE)x);
				else {
					function((TYPE)x, result);
					result.sum += Array::items[x];
					if (x + 1 < SIZE) result++;
				}
		}

		// double argument
		Table(TYPE(*function)(TYPE, TYPE), TYPE arg) {
			Array::count = SIZE;
			for (int x = 0; x < SIZE; x++)
				Array::items[x] = function(x, arg);
		}

		Table(std::initializer_list<TYPE> values) {
			for (TYPE value : values)
				add(value);
		}

		using Array::operator[];
		TYPE operator[](float index) {
			if (index < 0) return Array::items[0];
			else if (index >= (SIZE - 1)) return Array::items[SIZE - 1];
			else {
				const float x = std::floor(index);
				const int i = int(x);
				const float dx = index - x;
				const float dy = Array::items[i + 1] - Array::items[i];
				return Array::items[i] + dx * dy;
			}
		}
	};

	/// Audio delay object (fixed size)
	template<int SIZE>
	struct Delay : public Modifier {
		using Modifier::in;
		using Modifier::out;

		buffer buffer;
		float time = 1;
		int position = 0;

		Delay() : buffer(SIZE + 1, 0) { clear(); }

		void clear() {
			buffer.clear();
		}

		void input() override {
			buffer++ = in;
			position++;
			if (position == SIZE) {
				buffer.rewind();
				position = 0;
			}
		}

		signal tap(int delay) const {
			int read = (position - 1) - delay;
			if (read < 0)
				read += SIZE;
			return buffer[read];
		}

		signal tap(float delay) const {
			// Calculate the read position
			float read = static_cast<float>(position - 1) - delay;
			if (read < 0.f)
				read += SIZE;

			// Separate integer and fractional parts
			const int i = static_cast<int>(read);  // Integer part
			const float fraction = read - i;       // Fractional part

			// Use modulo to get the next index without branching
			const int j = (i + 1) % SIZE;          // Next index in circular buffer

			// Linear interpolation: buffer[i] + fraction * (buffer[j] - buffer[i])
			return buffer[i] + fraction * (buffer[j] - buffer[i]);
		}

		signal lagrange(float delay) const {
			// Calculate the read position
			float read = static_cast<float>(position - 1) - delay;
			if (read < 0.f)
				read += SIZE;

			// Separate integer and fractional parts
			int i = static_cast<int>(read);  // Integer part
			float x = read - i;              // Fractional part (0 ? x < 1)

			// Get four surrounding indices using modulo for circular buffer
			int i0 = (i - 1 + SIZE) % SIZE;
			int i1 = i;                      // Main sample
			int i2 = (i + 1) % SIZE;
			int i3 = (i + 2) % SIZE;

			// Read corresponding samples
			float y0 = buffer[i0];
			float y1 = buffer[i1];
			float y2 = buffer[i2];
			float y3 = buffer[i3];

			// Compute Lagrange interpolation (third-order)
			float c0 = (-x * (x - 1) * (x - 2)) / 6.0f;
			float c1 = ((x + 1) * (x - 1) * (x - 2)) / 2.0f;
			float c2 = (-x * (x + 1) * (x - 2)) / 2.0f;
			float c3 = (x * (x + 1) * (x - 1)) / 6.0f;

			return c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3;
		}


		signal tap() const {
			// Use modulo to get the next index without branching
			const int i = last.position;
			const int j = (i + 1) % SIZE;          // Next index in circular buffer

			// Linear interpolation: buffer[i] + fraction * (buffer[j] - buffer[i])
			return buffer[i] + last.fraction * (buffer[j] - buffer[i]);
		}

		virtual void process() override {
			out = tap();
			last.position = (last.position + 1) % SIZE;
		}

		struct Tap {
			int position;
			float fraction;
		} last;

		virtual void set(param samples) override {
			time = samples < SIZE ? (float)samples : SIZE;

			float read = static_cast<float>(position - 1) - time;
			if (read < 0.f)
				read += SIZE;

			last.position = static_cast<int>(read);  // Integer part
			last.fraction = read - last.position;	 // Fractional part
		}

		template<typename TIME>
		signal operator()(TIME& delay) {
			if constexpr (std::is_integral_v<TIME>)
				return tap((int)delay);
			else if constexpr (std::is_floating_point_v<TIME>)
				return tap((float)delay);
			else
				return tap((signal)delay);
		}

		template<typename TIME>
		signal operator()(const TIME& delay) {
			if constexpr (std::is_integral_v<TIME>)
				return tap((int)delay);
			else if constexpr (std::is_floating_point_v<TIME>)
				return tap((float)delay);
			else
				return tap((signal)delay);
		}

		unsigned int max() const { return SIZE; }
	};

	/// Audio delay object (resizable)
	template<>
	struct Delay<0> : public Modifier {
		using Modifier::in;
		using Modifier::out;

		buffer* buffer;
		float time = 1;
		int position = 0;
		int SIZE = 0;

		Delay() : buffer(new klang::buffer(1, 0)) { clear(); }

		void clear() {
			buffer->clear();
		}

		void resize(int samples) {
			if (samples != SIZE) {
				SIZE = samples;
				klang::buffer* new_buffer = new klang::buffer(SIZE + 1, 0);
				std::swap(buffer, new_buffer);
				delete new_buffer;
			}
		}

		void input() override {
			(*buffer)++ = in;
			position++;
			if (position == SIZE) {
				buffer->rewind();
				position = 0;
			}
		}

		signal tap(int delay) const {
			int read = (position - 1) - delay;
			if (read < 0)
				read += SIZE;
			return (*buffer)[read];
		}

		signal tap(float delay) const {
			// Calculate the read position
			float read = static_cast<float>(position - 1) - delay;
			if (read < 0.f)
				read += SIZE;

			// Separate integer and fractional parts
			const int i = static_cast<int>(read);  // Integer part
			const float fraction = read - i;       // Fractional part

			// Use modulo to get the next index without branching
			const int j = (i + 1) % SIZE;          // Next index in circular buffer

			// Linear interpolation: buffer[i] + fraction * (buffer[j] - buffer[i])
			return (*buffer)[i] + fraction * ((*buffer)[j] - (*buffer)[i]);
		}

		signal tap() const {
			// Use modulo to get the next index without branching
			const int i = last.position;
			const int j = (i + 1) % SIZE;          // Next index in circular buffer

			// Linear interpolation: buffer[i] + fraction * (buffer[j] - buffer[i])
			return (*buffer)[i] + last.fraction * ((*buffer)[j] - (*buffer)[i]);
		}

		virtual void process() override {
			out = tap();
			last.position = (last.position + 1) % SIZE;
		}

		struct Tap {
			int position;
			float fraction;
		} last;

		virtual void set(param samples) override {
			time = samples < SIZE ? (float)samples : SIZE;

			float read = static_cast<float>(position - 1) - time;
			if (read < 0.f)
				read += SIZE;

			last.position = static_cast<int>(read);  // Integer part
			last.fraction = read - last.position;	 // Fractional part
		}

		template<typename TIME>
		signal operator()(TIME& delay) {
			if constexpr (std::is_integral_v<TIME>)
				return tap((int)delay);
			else if constexpr (std::is_floating_point_v<TIME>)
				return tap((float)delay);
			else
				return tap((signal)delay);
		}

		template<typename TIME>
		signal operator()(const TIME& delay) {
			if constexpr (std::is_integral_v<TIME>)
				return tap((int)delay);
			else if constexpr (std::is_floating_point_v<TIME>)
				return tap((float)delay);
			else
				return tap((signal)delay);
		}

		unsigned int max() const { return SIZE; }
	};

	/// Wavetable-based oscillator
	class Wavetable : public Oscillator {
		using Oscillator::set;
	protected:
		buffer buffer;
		const int size;
	public:
		Wavetable(int size = 2048) : buffer(size), size(size) {}

		template<typename TYPE>
		Wavetable(TYPE oscillator, int size = 2048) : buffer(size), size(size) {
			operator=(oscillator);
		}

		signal& operator[](int index) {
			return buffer[index];
		}

		template<typename TYPE>
		Wavetable& operator=(TYPE& oscillator) {
			oscillator.set(fs / size);
			for (int s = 0; s < size; s++)
				buffer[s] = oscillator;
			return *this;
		}

		virtual void set(param frequency) override {
			Oscillator::frequency = frequency;
			increment = frequency * (size / fs);
		}

		virtual void set(param frequency, param phase) override {
			position = phase * float(size);
			set(frequency);
		}

		virtual void set(relative phase) override {

			offset = phase * float(size);
		}

		virtual void set(param frequency, relative phase) override {
			set(frequency);
			set(phase);
		}

		void process() override {
			position += { increment, size };
			out = buffer[position + offset /*klang::increment(offset, size)*/];
		}
	};

	/// Sample-based signal generator with variable-rate playback.
	class Sample : public Generator {
		using Generator::set;

	protected:
		buffer buffer;
		int size = 0;

	public:
		using Generator::operator();

		/// Optional root pitch in Hz and recording sample rate in samples per second.
		struct Info {
			Frequency frequency = 0;
			SampleRate samplerate = 0;
		} info;

		/// Select one-shot or looping playback.
		enum Mode { OneShot, Looped };
		Mode mode = OneShot;

		/// Buffer assignment with optional recording metadata and playback mode.
		struct Binding {
			const klang::buffer& source;
			std::optional<Info> info;
			std::optional<Mode> mode;

			Binding(const klang::buffer& source, Info info, std::optional<Mode> mode = std::nullopt)
				: source(source), info(info), mode(mode) {}

			template<typename TYPE, std::enable_if_t<std::is_same_v<TYPE, Mode>, int> = 0>
			Binding(const klang::buffer& source, TYPE mode)
				: source(source), mode(mode) {}
		};

		Sample() : buffer(nullptr, 0) {}

		signal& operator[](int index) {
			return buffer[index];
		}

		/// Borrow the sample storage and return to the start of the buffer.
		Sample& operator=(const klang::buffer& source) {
			size = source.size;
			if (size > 0) buffer.attach(source, size);
			reset();
			return *this;
		}

		/// Change the mode without moving the playback position.
		Sample& operator=(Mode mode) {
			this->mode = mode;
			return *this;
		}

		Sample& operator=(const Binding& binding) {
			if (binding.info) info = *binding.info;
			if (binding.mode) mode = *binding.mode;
			return *this = binding.source;
		}

		/// Set the playback speed, with one representing the original rate.
		void set(param rate) override {
			if (finite(rate.value)) this->rate = rate.value;
		}

		/// Set playback speed from a target frequency and the available metadata.
		template<typename TYPE, std::enable_if_t<std::is_same_v<TYPE, Frequency>, int> = 0>
		void set(TYPE frequency) {
			const float root = info.frequency.value;
			const float recorded = info.samplerate.f;
			const float reference = positive(root) ? root : positive(recorded) ? recorded : 0;
			if (reference > 0 && finite(frequency.value))
				rate = double(frequency.value) / reference;
		}

		Sample& operator()(Frequency frequency) {
			set(frequency);
			return *this;
		}

		/// Set playback speed and seek to a time in seconds.
		void set(param rate, param time) override {
			set(rate);
			if (finite(time.value)) position = double(time.value) * sourceRate();
		}

		/// Set a read offset in seconds.
		void set(relative time) override {
			if (finite(time.value)) offset = double(time.value) * sourceRate();
		}

		void set(param rate, relative time) override {
			set(rate);
			set(time);
		}

		/// Rewind the playback position.
		void reset() { position = 0; }

		void process() override {
			const bool looped = mode == Looped;
			double read = position + offset;
			if (size == 0 || (!looped && (read < 0 || read >= size))) {
				out = 0;
				return;
			}
			if (looped) read = wrap(read);
			const int index = int(read);
			const int next = index + 1 < size ? index + 1 : (looped ? 0 : index);
			const double fraction = read - index;
			out = buffer[index] * (1 - fraction) + buffer[next] * fraction;
			const float host = fs.f;
			const float recorded = info.samplerate.f;
			const double step = positive(recorded) && positive(host) ? rate * recorded / host : rate;
			position += step;
			if (looped) position = wrap(position);
		}

	private:
		double rate = 1, position = 0, offset = 0;

		static bool finite(float value) {
			std::uint32_t bits;
			std::memcpy(&bits, &value, sizeof(bits));
			return (bits & 0x7f800000u) != 0x7f800000u;
		}

		static bool positive(float value) { return finite(value) && value > 0; }

		float sourceRate() const {
			if (positive(info.samplerate.f)) return info.samplerate.f;
			return positive(fs.f) ? fs.f : 0;
		}

		double wrap(double index) const {
			if (index >= 0 && index < size) return index;
			index = std::fmod(index, double(size));
			if (index < 0) index += size;
			return index < size ? index : 0;
		}
	};
	inline constexpr Sample::Mode OneShot = Sample::OneShot;
	inline constexpr Sample::Mode Looped = Sample::Looped;

	/// Envelope object
	class Envelope : public Generator {
		using Generator::set;

	public:

		struct Follower;

		/// Abstract envelope ramp type
		struct Ramp : public Generator {
			float target;
			float rate;
			bool active = false;
		public:

			// Create a null ramp (full signal)
			Ramp(float value = 1.f) {
				setValue(value);
			}

			// Create a ramp from start to target over time (in seconds)
			Ramp(float start, float target, float time) {
				setValue(start);
				setTarget(target);
				setTime(time);
			}

			virtual ~Ramp() {}

			// Is ramp currently processing (ramping)?
			bool isActive() const {
				return active;
			}

			// Set a new target (retains rate)
			virtual void setTarget(float target) {
				Ramp::target = target;
				active = (out != target);
			}

			// Immediately jump to value (disables ramp)
			virtual void setValue(float value) {
				out = value;
				Ramp::target = value;
				active = false;
			}

			// Set rate of change (per sample)
			virtual void setRate(float rate) { Ramp::rate = rate; }

			// Set rate of change (by duration)
			virtual void setTime(float time) { Ramp::rate = time ? 1.f / (time * fs) : 0; }

			// Return the current output and advanced the ramp
			virtual signal operator++(int) = 0;

			void process() override { /* do nothing -> only process on ++ */ }
		};

		/// Linear envelope ramp (default)
		struct Linear : public Ramp {

			// Return the current output and process the next
			signal operator++(int) override {
				const signal output = out;

				if (active) {
					if (target > out) {
						out += rate;
						if (out >= target) {
							out = target;
							active = false;
						}
					}
					else {
						out -= rate;
						if (out <= target) {
							out = target;
							active = false;
						}
					}
				}

				return output;
			}
		};

		/// Envelope stage
		enum Stage { Sustain, Release, Off };
		/// Envelope mode
		enum Mode { Time, Rate };

		/// Envelope point (x,y)
		struct Point {
			float x, y;

			Point() : x(0), y(0) {}

			template<typename T1, typename T2>
			Point(T1 x, T2 y) : x(float(x)), y(float(y)) {}
		};

		/// @cond
		// Linked-list of points (for inline initialisation)
		struct Points : public Point {
			Points(float x, float y) {
				Point::x = x;
				Point::y = y;
				next = NULL;
			}
			~Points() {
				delete next;
			}

			Points& operator()(float x, float y) {
				last().next = new Points(x, y);
				return *this;
			}

			Points& last() {
				return next ? next->last() : *this;
			}

			int count() const {
				return next ? 1 + next->count() : 1;
			}

			Points* next;
		};
		/// @endcond

		/// Envelope loop
		struct Loop {
			Loop(int from = -1, int to = -1) : start(from), end(to) {}

			void set(int from, int to) { start = from; end = to; }
			void reset() { start = end = -1; }

			bool isActive() const { return start != -1 && end != -1; }

			int start;
			int end;
		};

		// Default Envelope (full signal)
		Envelope() : ramp(new Linear()) { set(Points(0.f, 1.f)); }

		// Creates a new envelope from a list of points, e.g. Envelope env = Envelope::Points(0,1)(1,0);
		Envelope(const Points& points) : ramp(new Linear()) { set(points); }

		// Creates a new envelope from a list of points, e.g. Envelope env = { { 0,1 }, { 1,0 } };
		Envelope(std::initializer_list<Point> points) : ramp(new Linear()) { set(points); }

		// Creates a copy of an envelope from another envelope
		Envelope(const Envelope& in) : ramp(new Linear()) { set(in.points); }

		virtual ~Envelope() {}

		// Checks if the envelope is at a specified stage (Sustain, Release, Off)
		bool operator==(Stage stage) const { return Envelope::stage == stage; }
		bool operator!=(Stage stage) const { return Envelope::stage != stage; }

		//operator float() const { return out; }

		// assign points (without recreating envelope)
		Envelope& operator=(std::initializer_list<Point> points) {
			set(points);
			return *this;
		}

		// Sets the envelope based on an array of points
		void set(const std::vector<Point>& points) {
			Envelope::points = points;
			initialise();
		}

		// Sets the envelope from a list of points, e.g. env.set( Envelope::Points(0,1)(1,0) );
		void set(const Points& point) {
			points.clear();

			const Points* pPoint = &point;
			while (pPoint) {
				points.push_back(*pPoint);
				pPoint = pPoint->next;
			}

			initialise();
		}

		// Converts envelope points based on relative time to absolute time
		void sequence() {
			float time = 0.f;
			for (Point& point : points) {
				const float delta = point.x;
				time += delta + 0.00001f;
				point.x = time;
			}
			initialise();
		}

		// Sets an envelope loop between two points
		void setLoop(int startPoint, int endPoint) {
			if (startPoint >= 0 && endPoint < points.size())
				loop.set(startPoint, endPoint);
		}

		// Retrieve value at time (in seconds)
		signal at(param time) const {
			if (points.empty()) return 0;
			Point last = { 0, points[0].y };
			for (const Point& point : points) {
				if (point.x >= time) {
					const float dx = point.x - last.x;
					const float dy = point.y - last.y;
					const float x = time - last.x;
					return dx == 0 ? last.y : (last.y + x * dy / dx);
				}
				last = point;
			}
			return points.back().y;
		}

		// Resets the envelope loop
		void resetLoop() {
			loop.reset();
			if (stage == Sustain && (point + 1) < points.size())
				setTarget(points[point + 1], points[point].x);
		}

		// Sets the current stage of the envelope
		void setStage(Stage stage) { this->stage = stage; }

		// Returns the current stage of the envelope
		const Stage getStage() const { return stage; }

		// Returns the total length of the envelope (ignoring loops)
		float getLength() const { return points.size() ? points[points.size() - 1].x : 0.f; }

		// Trigger the release of the envelope
		virtual void release(float time, float level = 0.f) {
			stage = Release;
			setTarget({ time, level }, 0);
			//ramp->setTime(time);
			//ramp->setTarget(0.f);
		}

		// Returns true if the envelope has finished (is off)
		bool finished() const {
			return getStage() == Stage::Off;
		}

		// Initialise a new envelope and clear any previous loop.
		void initialise() {
			loop.reset();
			restart();
		}

		/// Restart from the first point, preserving the configured loop.
		void restart() {
			point = 0;
			time = 0;
			timeInc = 1.0f / fs;
			stage = Sustain;
			if (points.size()) {
				out = points[0].y;
				ramp->setValue(points[0].y);
				if (points.size() > 1)
					setTarget(points[1], points[0].x);
			}
			else {
				out = 1.0f;
				ramp->setValue(1.0f);
			}
		}

		// Scales the envelope duration to specified length
		void resize(float length) {
			const float old_length = getLength();
			if (old_length == 0.0)
				return;

			const float multiplier = length / (fs * old_length);
			std::vector<Point>::iterator point = points.begin();
			while (point != points.end()) {
				point->x *= multiplier;
				point++;
			}

			initialise();
		}

		// Set the current envelope target
		void setTarget(const Point& point, float time = 0.0) {
			(this->*setTargetFunction)(point, time);
		}

		// Returns the output of the envelope and advances the envelope (for backwards compatibility)
		signal& operator++(int) {
			this->process();
			return out;
		}

		void process() {
			out = (*ramp)++;

			switch (stage) {
			case Sustain:
				time += timeInc;
				if (!ramp->isActive()) { // envelop segment end reached
					if (loop.isActive() && (point + 1) >= loop.end) {
						point = loop.start;
						ramp->setValue(points[point].y);
						if (loop.start != loop.end)
							setTarget(points[point + 1], points[point].x);
					}
					else if ((point + 1) < points.size()) {
						if (mode() == Rate || time >= points[point + 1].x) { // reached target point
							point++;
							ramp->setValue(points[point].y); // make sure exact value is set

							if ((point + 1) < points.size()) // new target point?
								setTarget(points[point + 1], points[point].x);
						}
					}
					else {
						stage = Off;
					}
				} break;
			case Release:
				if (!ramp->isActive()) //if(out == 0.0)
					stage = Off;
				break;
			case Off:
				break;
			}
		}

		// Retrieve a specified envelope point (read-only)
		const Point& operator[](int point) const {
			return points[point];
		}

		// Set the Ramp class (default: Envelope::Linear)
		void set(Ramp* ramp) {
			Envelope::ramp = std::shared_ptr<Ramp>(ramp);
			initialise();
		}

		void setMode(Mode mode) {
			if (mode == Time)
				setTargetFunction = &Envelope::setTargetTime;
			else
				setTargetFunction = &Envelope::setTargetRate;
		}

		Mode mode() const { return setTargetFunction == &Envelope::setTargetTime ? Time : Rate; }

	protected:

		void (Envelope::* setTargetFunction)(const Point& point, float time) = &Envelope::setTargetTime;

		void setTargetTime(const Point& point, float time = 0.0) {
			this->time = time;
			ramp->setTarget(point.y);
			ramp->setRate(abs(point.y - ramp->out) / ((point.x - time) * fs));
		}

		void setTargetRate(const Point& point, float rate = 0.0) {
			this->time = 0;
			if (point.x == 0) {
				ramp->setValue(point.y);
			}
			else {
				ramp->setTarget(point.y);
				ramp->setRate(point.x);
			}
		}

		std::vector<Point> points;
		Loop loop;

		int point;
		float time, timeInc;
		Stage stage;

		std::shared_ptr<Ramp> ramp;
	};

	/// Attack-Decay-Sustain-Release Envelope
	struct ADSR : public Envelope {
	private:
		using Envelope::Follower;
	public:
		param A, D, S, R;

		enum Mode { Time, Rate } mode = Time;

		ADSR() { set(0.5, 0.5, 1, 0.5); }

		void set(param attack, param decay, param sustain, param release) override {
			A = attack;
			D = decay + 0.005f;
			S = sustain;
			R = release + 0.005f;

			points.resize(3);
			points[0] = { 0, 0 };
			points[1] = { A, 1 };
			points[2] = { A + D, S };

			initialise();
			setLoop(2, 2);
		}

		void release(float time = 0.f, float level = 0.f) override {
			Envelope::release(time ? time : float(R), level);
		}

		bool operator==(Envelope::Stage stage) const {
			return getStage() == stage;
		}
	};

	/// FM operator
	template<class OSCILLATOR>
	struct Operator : public OSCILLATOR, public Input {
		Envelope env;
		Amplitude amp = 1.f;

		Operator& operator()(param f) { OSCILLATOR::set(f); return *this; }
		Operator& operator()(param f, relative phase) { OSCILLATOR::set(f, phase); return *this; }
		Operator& operator()(relative phase) { OSCILLATOR::set(phase); return *this; }

		virtual Operator& operator=(const Envelope::Points& points) {
			env = points;
			return *this;
		}

		virtual Operator& operator=(const Envelope& points) {
			env = points;
			return *this;
		}

		Operator& operator*(signal amp) {
			Operator::amp = amp;
			return *this;
		}

		virtual void process() override {
			OSCILLATOR::set(+in);
			OSCILLATOR::process();
			OSCILLATOR::out *= env++ * amp;
		}

		inline Operator& operator>>(Operator& carrier) {
			carrier << *this;
			return carrier;
		}
	};

	template<class OSCILLATOR>
	inline const signal& operator>>(klang::signal modulator, Operator<OSCILLATOR>& carrier) {
		carrier << modulator;
		return carrier;
	}

	/// Base class for UI / MIDI controll
	struct Controller {
	protected:
		virtual event control(int index, float value) {};
		virtual event preset(int index) {};
		virtual event midi(int status, int byte1, int byte2) {};
	public:
		virtual void onControl(int index, float value) { this->control(index, value); };
		virtual void onPreset(int index) { this->preset(index); };
		virtual void onMIDI(int status, int byte1, int byte2) { this->midi(status, byte1, byte2); }
	};

	/// Base class for mini-plugin
	struct Plugin : public Controller {
		virtual ~Plugin() {}

		template<typename DERIVED, typename... ARGS>
		static DERIVED* Create(ARGS&&... args) {
			static_assert(std::is_base_of_v<Plugin, DERIVED>);
			DERIVED* p = new DERIVED();
			p->controls.set(std::forward<ARGS>(args)...);
			return p;
		}

		Controls controls;
		Presets presets;
	};

	/// Effect mini-plugin (mono)
	struct Effect : public Plugin, public Modifier {
		virtual ~Effect() {}

		virtual void prepare() {};
		virtual void process() { out = in; }
		virtual void process(buffer buffer) {
			this->prepare();
			while (!buffer.finished()) {
				input(buffer);
				this->process();
				buffer++ = out;
#if HAS_KLANG_DEBUG
				debug.buffer++;
#endif
			}
		}
	};

	/// Sound mini-plugin (mono). Input is available through `in`, but is silent
	/// unless a model explicitly routes it to `out` or `debug`.
	struct Sound : Effect {
		using Effect::process;
		void process() override { out = 0; }
	};

	/// Base class for synthesiser notes
	template<class SYNTH>
	class NoteBase : public Controller {
		SYNTH* synth;

		class Controls {
			klang::Controls* controls = nullptr;
		public:
			Controls& operator=(klang::Controls& controls) { Controls::controls = &controls; return *this; }
			//signal& operator[](int index) { return controls->operator[](index).operator signal & (); }
			//const signal& operator[](int index) const { return controls->operator[](index).operator const signal & (); }
			Control& operator[](int index) { return controls->operator[](index); }
			const Control& operator[](int index) const { return controls->operator[](index); }
			unsigned int size() { return controls ? controls->size() : 0; }
		};

	protected:
		virtual event on(Pitch p, Velocity v) {}
		virtual event off(Velocity v = 0) { stage = Off; }

		//SYNTH* getSynth() { return synth; }
		auto getSynth() { return static_cast<std::remove_pointer_t<decltype(synth)>*>(synth); }
	public:
		Pitch pitch;
		Velocity velocity;
		Controls controls;

		NoteBase() : synth(nullptr) {}
		virtual ~NoteBase() {}

		void attach(SYNTH* synth) {
			NoteBase::synth = synth;
			controls = synth->controls;
			init();
		}

		virtual void init() {}

		virtual void start(Pitch p, Velocity v) {
			stage = Onset;
			pitch = p;
			velocity = v;
			on(pitch, velocity);
			stage = Sustain;
		}

		virtual bool release(Velocity v = 0) {
			if (stage == Off)
				return true;

			if (stage != Release) {
				stage = Release;
				off(v);
			}

			return stage == Off;
		}

		virtual bool stop(Velocity v = 0) {
			stage = Off;
			return true;
		}

		bool finished() const { return stage == Off; }

		enum Stage { Onset, Sustain, Release, Off } stage = Off;

		virtual void controlChange(int controller, int value) { midi(0xB0, controller, value); };
	};

	struct Synth;

	/// Synthesiser note (mono)
	struct Note : public NoteBase<Synth>, public Generator {
		virtual void prepare() {}
		virtual void process() override = 0;
		virtual bool process(buffer buffer) {
			this->prepare();
			while (!buffer.finished()) {
				this->process();
				buffer++ += out;
#if HAS_KLANG_DEBUG
				debug.buffer++;
#endif
			}
			return !finished();
		}
		virtual bool process(buffer* buffer) {
			return this->process(buffer[0]);
		}
	};

	/// Synthesiser note array
	template<class SYNTH, class NOTE = Note>
	struct Notes : Array<NOTE*, 128> {
		SYNTH* synth;
		typedef Array<NOTE*, 128> Array;
		using Array::items;
		using Array::count;

		Notes(SYNTH* synth) : synth(synth) {
			for (int n = 0; n < 128; n++)
				items[n] = nullptr;
		}
		virtual ~Notes();

		template<class TYPE>
		void add(int count) {
			for (int n = 0; n < count; n++) {
				TYPE* note = new TYPE();
				note->attach(synth);
				Array::add(note);
			}
		}

		// returns index of a 'free' note (stealing oldest, if required)
		unsigned int noteOns = 0;				// number of NoteOn events processed
		unsigned int noteStart[128] = { 0 };	// track age of notes (for note stealing)

		int assign() {
			// favour unused voices
			for (unsigned int i = 0; i < count; i++) {
				if (items[i]->stage == NOTE::Off) {
					noteStart[i] = noteOns++;
					return i;
				}
			}

			// no free notes => steal oldest released note?
			int oldest = -1;
			unsigned int oldest_start = 0;
			for (unsigned int i = 0; i < count; i++) {
				if (items[i]->stage == NOTE::Release) {
					if (oldest == -1 || noteStart[i] < oldest_start) {
						oldest = i;
						oldest_start = noteStart[i];
					}
				}
			}
			if (oldest != -1) {
				noteStart[oldest] = noteOns++;
				return oldest;
			}

			// no available released notes => steal oldest playing note
			oldest = -1;
			oldest_start = 0;
			for (unsigned int i = 0; i < count; i++) {
				if (oldest == -1 || noteStart[i] < oldest_start) {
					oldest = i;
					oldest_start = noteStart[i];
				}
			}
			noteStart[oldest] = noteOns++;
			return oldest;
		}
	};

	/// Synthesiser object (mono)
	struct Synth : public Effect {
		typedef Note Note;

		Notes<Synth, Note> notes;

		Synth() : notes(this) {}
		virtual ~Synth() {}

		//virtual void presetLoaded(int preset) { }
		//virtual void optionChanged(int param, int item) { }
		//virtual void buttonPressed(int param) { };

		int indexOf(Note* note) const {
			int index = 0;
			for (const auto* n : notes.items) {
				if (note == n)
					return index;
				index++;
			}
			return -1; // not found
		}

		// pass to synth and notes
		virtual event onControl(int index, float value) override {
			this->control(index, value);
			for (unsigned int n = 0; n < notes.count; n++)
				if (notes[n]->stage != Note::Off)
					notes[n]->onControl(index, value);
		};

		// pass to synth and notes
		virtual event onMIDI(int status, int byte1, int byte2) override {
			this->midi(status, byte1, byte2);
			for (unsigned int n = 0; n < notes.count; n++)
				if (notes[n]->stage != Note::Off)
					notes[n]->onMIDI(status, byte1, byte2);
		}

		// pass to synth and notes
		virtual event onPreset(int index) override {
			this->preset(index);
			for (unsigned int n = 0; n < notes.count; n++)
				if (notes[n]->stage != Note::Off)
					notes[n]->onPreset(index);
		};

		// assign and start note
		virtual event noteOn(int pitch, float velocity) {
			const int n = notes.assign();
			if (n != -1)
				notes[n]->start((float)pitch, velocity);
		}

		// trigger note off (release)
		virtual event noteOff(int pitch, float velocity) {
			for (unsigned int n = 0; n < notes.count; n++)
				if (notes[n]->pitch == pitch && notes[n]->stage == Note::Sustain)
					notes[n]->release(velocity);
		}

		virtual event allNotesOff(float velocity = 0.f) {
			for (unsigned int n = 0; n < notes.count; n++)
				if (notes[n]->stage != Note::Off)
					notes[n]->release(velocity);
		}

		// post processing (see Effect::process)
		virtual void process() override { out = in; }
		virtual void process(buffer buffer) override { Effect::process(buffer); }

		virtual bool playing() const {
			for (unsigned int n = 0; n < notes.count; n++)
				if (notes[n]->stage != Note::Off)
					return true;
			return false;
		}

		virtual void process(float* buffer, int length, float* parameters = nullptr) {
			klang::buffer mono(buffer, length);

			// sync parameters
			if (parameters) {
				for (unsigned int c = 0; c < controls.size(); c++)
					controls[c].set(parameters[c]);
			}

			// generate note audio
			for (unsigned int n = 0; n < notes.count; n++) {
				Note* note = notes[n];
				if (note->stage != Note::Off) {
					if (!note->process(mono))
						note->stop();
				}
			}

			// apply post processing
			this->process(mono);

			// sync update (changed by process())
			if (parameters) {
				for (unsigned int c = 0; c < controls.size(); c++)
					parameters[c] = controls[c].value;
			}
		}
	};

	template<class SYNTH, class NOTE>
	inline Notes<SYNTH, NOTE>::~Notes() {
		for (unsigned int n = 0; n < count; n++) {
			NOTE* tmp = items[n];
			items[n] = nullptr;
			delete tmp;
		}
	}

	namespace Mono { using namespace klang; }
	namespace mono { using namespace klang; }

	/// Objects supporting stereo audio functionality.
	namespace Stereo {
		/// Stereo audio signal
		typedef signals<2> signal;

		/// Stereo sample frame
		struct frame {
			mono::signal& l;
			mono::signal& r;

			frame(mono::signal& left, mono::signal& right) : l(left), r(right) {}
			frame(signal& signal) : l(signal.l), r(signal.r) {}

			frame& operator+=(const frame& x) { l += x.l; r += x.r; return *this; }
			frame& operator-=(const frame& x) { l -= x.l; r -= x.r; return *this; }
			frame& operator*=(const frame& x) { l *= x.l; r *= x.r; return *this; }
			frame& operator/=(const frame& x) { l /= x.l; r /= x.r; return *this; }

			frame& operator+=(const signal x) { l += x.l; r += x.r; return *this; }
			frame& operator-=(const signal x) { l -= x.l; r -= x.r; return *this; }
			frame& operator*=(const signal x) { l *= x.l; r *= x.r; return *this; }
			frame& operator/=(const signal x) { l /= x.l; r /= x.r; return *this; }

			frame& operator+=(const mono::signal x) { l += x; r += x; return *this; }
			frame& operator-=(const mono::signal x) { l -= x; r -= x; return *this; }
			frame& operator*=(const mono::signal x) { l *= x; r *= x; return *this; }
			frame& operator/=(const mono::signal x) { l /= x; r /= x; return *this; }

			frame& operator+=(float x) { l += x; r += x; return *this; }
			frame& operator-=(float x) { l -= x; r -= x; return *this; }
			frame& operator*=(float x) { l *= x; r *= x; return *this; }
			frame& operator/=(float x) { l /= x; r /= x; return *this; }

			frame& operator+=(double x) { l += (float)x; r += (float)x; return *this; }
			frame& operator-=(double x) { l -= (float)x; r -= (float)x; return *this; }
			frame& operator*=(double x) { l *= (float)x; r *= (float)x; return *this; }
			frame& operator/=(double x) { l /= (float)x; r /= (float)x; return *this; }

			frame& operator+=(int x) { l += (float)x; r += (float)x; return *this; }
			frame& operator-=(int x) { l -= (float)x; r -= (float)x; return *this; }
			frame& operator*=(int x) { l *= (float)x; r *= (float)x; return *this; }
			frame& operator/=(int x) { l /= (float)x; r /= (float)x; return *this; }

			signal operator+(const signal x) const { return { l + x.l, r + x.r }; }
			signal operator-(const signal x) const { return { l - x.l, r - x.r }; }
			signal operator*(const signal x) const { return { l * x.l, r * x.r }; }
			signal operator/(const signal x) const { return { l / x.l, r / x.r }; }

			signal operator+(const mono::signal x) const { return { l + x, r + x }; }
			signal operator-(const mono::signal x) const { return { l - x, r - x }; }
			signal operator*(const mono::signal x) const { return { l * x, r * x }; }
			signal operator/(const mono::signal x) const { return { l / x, r / x }; }

			signal operator+(float x) const { return { l + x, r + x }; }
			signal operator-(float x) const { return { l - x, r - x }; }
			signal operator*(float x) const { return { l * x, r * x }; }
			signal operator/(float x) const { return { l / x, r / x }; }

			signal operator+(double x) const { return { l + (float)x, r + (float)x }; }
			signal operator-(double x) const { return { l - (float)x, r - (float)x }; }
			signal operator*(double x) const { return { l * (float)x, r * (float)x }; }
			signal operator/(double x) const { return { l / (float)x, r / (float)x }; }

			signal operator+(int x) const { return { l + (float)x, r + (float)x }; }
			signal operator-(int x) const { return { l - (float)x, r - (float)x }; }
			signal operator*(int x) const { return { l * (float)x, r * (float)x }; }
			signal operator/(int x) const { return { l / (float)x, r / (float)x }; }

			frame& operator=(const signal& signal) {
				l = signal.l;
				r = signal.r;
				return *this;
			}

			mono::signal mono() const {
				return (l + r) * 0.5f;
			}
		};

		/// Audio input object (stereo)
		struct Input : Generic::Input<signal> { virtual ~Input() {} };
		/// Audio output object (stereo)
		struct Output : Generic::Output<signal> { virtual ~Output() {} };
		/// Signal generator object (stereo output)
		struct Generator : Generic::Generator<signal> { virtual ~Generator() {} };
		/// Signal modifier object (stereo, input-output)
		struct Modifier : Generic::Modifier<signal> { virtual ~Modifier() {} };
		/// Audio oscillator object (stereo, output)
		struct Oscillator : Generic::Oscillator<signal> { virtual ~Oscillator() {} };

		//inline Modifier& operator>>(signal input, Modifier& modifier) {
		//	modifier << input;
		//	return modifier;
		//}

		/// Stereo audio buffer
		// interleaved access to non-interleaved stereo buffers
		struct buffer {
			typedef Stereo::signal signal;
			mono::buffer &left, &right;

			buffer(const buffer& buffer) : left(buffer.left), right(buffer.right) { rewind(); }
			buffer(mono::buffer& left, mono::buffer& right) : left(left), right(right) { rewind(); }

			operator const signal() const { return { left, right }; }
			operator frame () { return { left, right }; }
			bool finished() const { return left.finished() && right.finished(); }
			frame operator++(int) { return { left++, right++ }; }

			frame operator=(const signal& in) {
				return { left = in.l, right = in.r };
			}

			buffer& operator=(const buffer& in) {
				left = in.left;
				right = in.right;
				return *this;
			}

			buffer& operator+=(const signal& in) {
				left += in.l;
				right += in.r;
				return *this;
			}

			buffer& operator=(const frame& in) { left = in.l;  right = in.r;		return *this; }
			buffer& operator+=(const frame& in) { left += in.l; right += in.r;	return *this; }
			buffer& operator*=(const frame& in) { left *= in.l; right *= in.r;	return *this; }

			buffer& operator=(const mono::signal in) { left = in;  right = in;	return *this; }
			buffer& operator+=(const mono::signal in) { left += in; right += in; return *this; }
			buffer& operator*=(const mono::signal in) { left *= in; right *= in; return *this; }

			frame operator[](int index) {
				return { left[index], right[index] };
			}

			signal operator[](int index) const {
				return { left[index], right[index] };
			}

			mono::buffer& channel(int index) {
				return index == 1 ? right : left;
			}

			void clear() {
				left.clear();
				right.clear();
			}

			void clear(int size) {
				left.clear(size);
				right.clear(size);
			}

			void rewind() {
				left.rewind();
				right.rewind();
			}
		};

		namespace interleaved {
			using buffer = klang::interleaved::buffer<2>;
		}

		/// Stereo audio object adapter
		template<class TYPE>
		struct Bank : klang::Bank<TYPE, 2> {};

		/// Audio delay object (stereo)
		template<int SIZE>
		struct Delay : Bank<klang::Delay<SIZE>> {
			using Bank<klang::Delay<SIZE>>::items;
			using Bank<klang::Delay<SIZE>>::in;
			using Bank<klang::Delay<SIZE>>::out;

			void clear() {
				items[0].clear();
				items[1].clear();
			}

			klang::Delay<SIZE>& l, & r;
			Delay<SIZE>() : l(items[0]), r(items[1]) {}

			signal tap(int delay) const {
				int read = (items[0].position - 1) - delay;
				if (read < 0)
					read += SIZE;
				return { items[0].buffer[read], items[1].buffer[read] };
			}

			signal tap(float delay) const {
				float read = (float)(items[0].position - 1) - delay;
				if (read < 0.f)
					read += SIZE;

				const float f = floor(read);
				delay = read - f;

				const int i = (int)read;
				const int j = (i == (SIZE - 1)) ? 0 : (i + 1);

				return { items[0].buffer[i] * (1.f - delay) + items[0].buffer[j] * delay,
						 items[1].buffer[i] * (1.f - delay) + items[1].buffer[j] * delay };
			}

			virtual void process() override {
				out = tap(items[0].time);
			}

			template<typename TIME>
			signal operator()(const TIME& delay) {
				if constexpr (std::is_integral_v<TIME>)
					return tap((int)delay);
				else if constexpr (std::is_floating_point_v<TIME>)
					return tap((float)delay);
				else if constexpr (std::is_same_v<TIME, signal>) // stereo signal (use for l/r delay times)
					return { items[0].tap(delay.l), items[1].tap(delay.r) };
				else
					return tap((klang::signal)delay); // else treat as single signal
			}

			unsigned int max() const { return SIZE; }
		};

		/// Stereo effect mini-plugin
		struct Effect : public Plugin, public Modifier {
			virtual ~Effect() {}

			virtual void prepare() {};
			virtual void process() { out = in; };
			virtual void process(Stereo::buffer buffer) {
				this->prepare();
				while (!buffer.finished()) {
					input(buffer);
					this->process();
					buffer++ = out;
#if HAS_KLANG_DEBUG
					debug.buffer++;
#endif
				}
			}
			/// Process interleaved host frames; inherited by the current Stereo::Sound.
			virtual void process(interleaved::buffer buffer) {
				this->prepare();
				while (!buffer.finished()) {
					input(buffer);
					this->process();
					buffer++ = out;
#if HAS_KLANG_DEBUG
					debug.buffer++;
#endif
				}
			}

		};

		/// Sound mini-plugin (stereo). Input is available through `in`, but is
		/// silent unless a model explicitly routes it to `out` or `debug`.
		struct Sound : Effect {
			using Effect::process;
			void process() override { out = 0; }
		};

		struct Synth;

		/// Base class for stereo synthesiser note
		struct Note : public NoteBase<Synth>, public Generator {
			//virtual signal output() { return 0; };

			virtual void prepare() {}
			virtual void process() override = 0;
			virtual bool process(Stereo::buffer buffer) {
				this->prepare();
				while (!buffer.finished()) {
					this->process();
					buffer++ += out;
				}
				return !finished();
			}
			virtual bool process(mono::buffer* buffers) {
				buffer buffer = { buffers[0], buffers[1] };
				return this->process(buffer);
			}
		};

		namespace Mono {
			struct Note : public Stereo::Note, public klang::Mono::Generator {
				using klang::Mono::Generator::out;

				virtual void prepare() override {}
				virtual void process() override = 0;
				virtual bool process(Stereo::buffer buffer) override {
					this->prepare();
					while (!buffer.finished()) {
						this->process();
						buffer.left += out;
						buffer.right += out;
						buffer++;
					}
					return !finished();
				}
			};
		}

		/// Synthesier mini-plugin (stereo)
		struct Synth : public Effect {
			typedef Stereo::Note Note;

			struct Mono { typedef Stereo::Mono::Note Note; };

			/// Synthesiser note array (stereo)
			struct Notes : klang::Notes<Synth, Note> {
				using klang::Notes<Synth, Note>::Notes;
			} notes;

			Synth() : notes(this) {}
			virtual ~Synth() {}

			//virtual void presetLoaded(int preset) { }
			//virtual void optionChanged(int param, int item) { }
			//virtual void buttonPressed(int param) { };

			int indexOf(Note* note) const {
				int index = 0;
				for (const auto* n : notes.items) {
					if (note == n)
						return index;
					index++;
				}
				return -1; // not found
			}

			// pass to synth and notes
			virtual event onControl(int index, float value) override {
				this->control(index, value);
				for (unsigned int n = 0; n < notes.count; n++)
					if (notes[n]->stage != Note::Off)
						notes[n]->onControl(index, value);
			};

			// pass to synth and notes
			virtual event onMIDI(int status, int byte1, int byte2) override {
				this->midi(status, byte1, byte2);
				for (unsigned int n = 0; n < notes.count; n++)
					if (notes[n]->stage != Note::Off)
						notes[n]->onMIDI(status, byte1, byte2);
			}

			// pass to synth and notes
			virtual event onPreset(int index) override {
				this->preset(index);
				for (unsigned int n = 0; n < notes.count; n++)
					if (notes[n]->stage != Note::Off)
						notes[n]->onPreset(index);
			};

			// assign and start note
			virtual event noteOn(int pitch, float velocity) {
				const int n = notes.assign();
				if (n != -1)
					notes[n]->start((float)pitch, velocity);
			}

			// trigger note off (release)
			virtual event noteOff(int pitch, float velocity) {
				for (unsigned int n = 0; n < notes.count; n++)
					if (notes[n]->pitch == pitch && notes[n]->stage == Note::Sustain)
						notes[n]->release(velocity);
			}

			virtual event allNotesOff(float velocity = 0.f) {
				for (unsigned int n = 0; n < notes.count; n++)
					if (notes[n]->stage != Note::Off)
						notes[n]->release(velocity);
			}

			// post processing (see Effect::process)
			virtual void process() override { out = in; }
			virtual void process(buffer buffer) override { Effect::process(buffer); }
			virtual void process(interleaved::buffer buffer) override { Effect::process(buffer); }

			virtual bool playing() const {
				for (unsigned int n = 0; n < notes.count; n++)
					if (notes[n]->stage != Note::Off)
						return true;
				return false;
			}

			virtual void process(float** buffers, int length, float* parameters = nullptr) {
				klang::buffer left(buffers[0], length);
				klang::buffer right(buffers[1], length);
				klang::Stereo::buffer buffer(left, right);

				// sync parameters
				if (parameters) {
					for (unsigned int c = 0; c < controls.size(); c++)
						controls[c].set(parameters[c]);
				}

				// generate note audio
				for (unsigned int n = 0; n < notes.count; n++) {
					Note* note = notes[n];
					if (note->stage != Note::Off) {
						if (!note->process(buffer))
							note->stop();
					}
				}

				// apply post processing
				this->process(buffer);

				// sync update (changed by process())
				if (parameters) {
					for (unsigned int c = 0; c < controls.size(); c++)
						parameters[c] = controls[c].value;
				}
			}
		};
	}

	/// @cond
	namespace stereo {
		using namespace Stereo;
	}
	/// @endcond

	/// Feed audio source to destination (with source processing)
	template<typename SOURCE, typename DESTINATION, class = decltype(
		detail::flow_destination<SOURCE&, DESTINATION>(std::bool_constant<
			is_derived_from<Input, DESTINATION>() ||
			is_derived_from<Stereo::Input, DESTINATION>()>{}))>
	inline DESTINATION& operator>>(SOURCE& source, DESTINATION& destination) {
		if constexpr (is_derived_from<Input, DESTINATION>())
			destination.input(source); // input to destination (enables overriding of <<)
		else if constexpr (is_derived_from<Stereo::Input, DESTINATION>())
			destination.input(source); // input to destination (enables overriding of <<)
		else
			destination << source; // copy to destination
		return destination;
	}

	/// Feed audio source to destination (no source processing)
	template<typename SOURCE, typename DESTINATION, class = decltype(
		detail::flow_destination<const SOURCE&, DESTINATION>(std::bool_constant<
			is_derived_from<Input, DESTINATION>() ||
			is_derived_from<Stereo::Input, DESTINATION>()>{}))>
	inline DESTINATION& operator>>(const SOURCE& source, DESTINATION& destination) {
		if constexpr (is_derived_from<Input, DESTINATION>())
			destination.input(source); // input to destination (enables overriding of <<)
		else if constexpr (is_derived_from<Stereo::Input, DESTINATION>())
			destination.input(source); // input to destination (enables overriding of <<)
		else
			destination << source; // copy to destination
		return destination;
	}

	/** Fast scalar approximations. Angles use radians unless a `p` suffix
	 * identifies an unsigned 32-bit phase covering one complete turn.
	 * Sine uses the retained V2/Farbrausch range reduction and Robin Green
	 * odd polynomial. Cosine reuses that polynomial with direct quadrant
	 * reduction, avoiding an added pi/2 before the existing modulo step.
	 */
	namespace fast {
		constexpr float twoPi = float(2.0 * 3.1415926535897932384626433832795);

		namespace detail {
			inline float sin(float x) {
				const float x2 = x * x;
				return (((-0.00018542f * x2 + 0.0083143f) * x2 - 0.16666f) * x2 + 1.0f) * x;
			}
		}

		/// Approximate sine of a finite angle in radians.
		inline float sin(float x) {
			x = fast_mod2pi(x);
			if (x > 3 / 2.f * pi)
				x -= twoPi;
			else if (x > pi / 2)
				x = pi - x;
			return detail::sin(x);
		}

		/// Approximate cosine of a finite angle in radians.
		inline float cos(float x) {
			x = fast_mod2pi(x);
			x = x < pi ? pi / 2.f - x : x - 3.f / 2.f * pi;
			return detail::sin(x);
		}

		/// Approximate sine from an unsigned 32-bit phase covering one turn.
		inline float sinp(unsigned int phase) {
			float x = fast_modp(phase);
			if (x > 3.f / 2.f * pi)
				x -= twoPi;
			else if (x > pi / 2.f)
				x = pi - x;
			return detail::sin(x);
		}

		/// Approximate cosine from an unsigned 32-bit phase covering one turn.
		inline float cosp(unsigned int phase) {
			float x = fast_modp(phase);
			x = x < pi ? pi / 2.f - x : x - 3.f / 2.f * pi;
			return detail::sin(x);
		}
	}

	/// Common audio generators / oscillators.
	namespace Generators {
		using namespace klang;

		/// Simple oscillators
		namespace Basic {
			/// Sine wave oscillator
			struct Sine : public Oscillator {
				void process() {
					out = sin(position.wrapped(offset));
					position += increment;
				}
			};

			/// Saw wave oscillator (aliased)
			struct Saw : public Oscillator {
				void process() {
					out = position.wrapped(offset) * pi.inv - 1.f;
					position += increment;
				}
			};

			/// Aliased 0-to-1 ramp; frequency in Hz, absolute phase in radians, like Basic::Saw.
			struct Phasor : Saw {
				void process() override {
					Saw::process();
					out = out * 0.5f + 0.5f;
				}
			};

			/// Triangle wave oscillator (aliased)
			struct Triangle : public Oscillator {
				void process() {
					out = abs(2.f * position.wrapped(offset) * pi.inv - 2) - 1.f;
					position += increment;
				}
			};

			/// Square wave oscillator (aliased)
			struct Square : public Oscillator {
				void process() {
					out = position.wrapped(offset) > pi ? 1.f : -1.f;
					position += increment;
				}
			};

			/// Pulse wave oscillator (aliased)
			struct Pulse : public Oscillator {
				param duty = 0.5f;

				using Oscillator::set;
				void set(param frequency, param phase, param duty) {
					set(frequency, phase);
					Pulse::duty = duty;
				}

				void process() {
					out = position.wrapped(offset) > (duty * pi) ? 1.f : -1.f;
					position += increment;
				}
			};

			/// White noise generator
			struct Noise : public Generator {
				void process() {
					out = rand() * 2.f / (const float)RAND_MAX - 1.f;
				}
			};
		};

		/// Fast oscillators and phase helpers.
		namespace Fast {
			constexpr float twoPi = float(2.0 * 3.1415926535897932384626433832795);
			constexpr float twoPiInv = float(1.0 / twoPi);

			/// Signed phase step stored modulo one turn (2^32 ticks).
			struct Increment {
				signed int amount = 0;
				void reset() { amount = 0; }

				void set(Frequency hz) {
					double cycles = fs > 0 && std::isfinite(hz.value) ? double(hz.value) / fs : 0;
					if (cycles <= -1 || cycles >= 1)
						cycles = std::fmod(cycles, 1.0);
					const unsigned int bits = static_cast<unsigned int>(
						static_cast<long long>(cycles * 4294967296.0));
					std::memcpy(&amount, &bits, sizeof(amount));
				}

				// Signed principal step in cycles; phase addition uses the wrapping bits.
				operator float() const { return float(double(amount) / 4294967296.0); }
				Increment operator+(const Increment& other) const {
					Increment result;
					const unsigned int bits = static_cast<unsigned int>(amount) + static_cast<unsigned int>(other.amount);
					std::memcpy(&result.amount, &bits, sizeof(bits));
					return result;
				}
			};

			/// Wrapping oscillator phase; setters take radians, conversion gives cycles.
#pragma float_control(precise, on, push)
			struct Phase {
				unsigned int position = 0;

				Phase& operator=(klang::Phase phase) {
					double cycles = std::isfinite(phase.value) ? double(phase.value) / twoPi : 0;
					cycles -= std::floor(cycles);
					position = cycles < 1 ? static_cast<unsigned int>(cycles * 4294967296.0) : 0;
					return *this;
				}

				// Full counter precision for transition integration, including very low Hz.
				double cycles() const { return double(position) / 4294967296.0; }
				operator float() const {
					const unsigned int bits = (position >> 9) | 0x3f800000;
					float value;
					std::memcpy(&value, &bits, sizeof(value));
					return value - 1.f;
				}

				float operator+(const Phase& offset) const {
					unsigned int phase = position + offset.position + 0x40000000;
					if (phase & 0x80000000)
						phase = ~phase;
					const unsigned int bits = (phase >> 8) | 0x3f800000;
					float value;
					std::memcpy(&value, &bits, sizeof(value));
					return value * pi - 1.5f * pi;
				}
				float radians() const { return float(cycles() * twoPi); }
				Phase& operator+=(const Increment step) {
					position += static_cast<unsigned int>(step.amount);
					return *this;
				}
			};
#pragma float_control(pop)

			/// Sine wave oscillator (band-limited, optimised)
			struct Sine : public Oscillator {
				Sine() { set(frequency); }
				void reset() override {
					Sine::position = Oscillator::position = 0;
					Sine::offset = Oscillator::offset = 0;
					set(Oscillator::frequency, 0.f);
				}

				void set(param frequency) override {
					if (frequency != Oscillator::frequency || sampleRate != double(fs)) {
						sampleRate = fs;
						Oscillator::frequency = frequency;
						increment.set(frequency);
					}
				}

				void set(param frequency, param phase) override { // set frequency and phase
					Sine::position = Oscillator::position = phase;
					Sine::offset = Oscillator::offset = 0;
					set(frequency);
				}

				void set(param frequency, relative phase) override { // set frequency and phase
					set(frequency);
					set(phase);
				}

				void set(relative phase) override { // set frequency and phase
					Sine::offset = Oscillator::offset = phase * twoPi;
				}

				void process() override {
					out = klang::fast::sinp(position.position + offset.position);
					position += increment;
				}

			protected:
				double sampleRate = 0;
				Fast::Increment increment;
				Fast::Phase position, offset;
			};

			/// Aliased 0-to-1 ramp using an integer wrapping phase.
			struct Phasor : Oscillator {
				Phasor() { set(frequency); }

				void reset() override {
					Phasor::position = Oscillator::position = 0;
				}

				void set(param frequency) override {
					if (frequency != Oscillator::frequency || sampleRate != double(fs)) {
						sampleRate = fs;
						Oscillator::frequency = frequency;
						increment.set(frequency);
					}
				}

				void set(param frequency, param phase) override {
					Phasor::position = Oscillator::position = phase;
					set(frequency);
				}

				void set(param frequency, relative phase) override {
					set(frequency);
					set(phase);
				}

				void set(relative phase) override {
					Phasor::offset = Oscillator::offset = phase * twoPi;
				}

				void process() override {
					Fast::Phase phase = position;
					phase.position += offset.position;
					out = float(phase);
					position += increment;
				}

			protected:
				double sampleRate = 0;
				Fast::Increment increment;
				Fast::Phase position, offset;
			};

			/// White noise generator (optimised)
			struct Noise : public Generator {
				static constexpr unsigned int bias = 0b1000011100000000000000000000000;
				/// @cond
				union { unsigned int i; float f; };
				/// @endcond
				void process() {
					i = ((rand() & 0b111111111111111UL) << 1) | bias;
					out = f - 257.f;
				}
			};
		};

		/// Sample-averaged oscillator waveforms.
		namespace OSM {
			/** V2 oscillator state machine, with float arithmetic in the sample loop.
			 * Based on Farbrausch V2 (Tammo Hinrichs; C++ port Fabian Giesen).
			 * Averages the interval ending at the current phase, then advances.
			 * Frequency: abs(Hz) < sample rate; phase: radians; duty: [0,1].
			 * Zero Hz holds the point value. Unsupported/invalid Hz holds phase.
			 * Box averaging reduces aliasing; it is not an ideal band-limit.
			 * Negative Hz reflects phase in set(); both directions use the forward state machine.
			 * See V2-SOURCE-REVIEW.md and OSM-STATUS.md for provenance and limits.
			 */
#if defined(_MSC_VER)
#define KLANG_OSM_INLINE __forceinline
#elif defined(__clang__) || defined(__GNUC__)
#define KLANG_OSM_INLINE inline __attribute__((always_inline))
#else
#define KLANG_OSM_INLINE inline
#endif
			struct StateMachine {
				using Waveform = float(StateMachine::*)();
				const Waveform waveform;
				KLANG_OSM_INLINE StateMachine(Waveform waveform) : waveform(waveform) {}

				// Transition bits: wrap:previous_up:current_up; "up" means phase < breakpoint.
				// Internal phase always travels forwards, including for negative Hz.
				// Codes 001/110 are retained for comparison but cannot occur here.
				// The stored state contains only the two history bits; tick() adds wrap.
				enum State { Down = 0, ReversePeak = 1, UpDown = 2, Up = 3,
							DownUpDown = 4, DownUp = 5, ReverseWrap = 6, UpDownUp = 7 };
				static constexpr double turn = 4294967296.0;
				static constexpr float tickScale = 1.f / 4294967296.f;
				Fast::Increment increment;
				Fast::Phase offset, phaseOffset;
				unsigned long long breakpoint = 0, threshold = 0;
				// Exact breakpoint is integer + fraction. Reflected phase has that same
				// fraction; forward phase is integer. Cache corrections in cycle units.
				float fraction = 0, phaseFraction = 0, peakFraction = 0;
				State state = Down;
				bool reverse = false;
				param frequency = 0;
				float sampleRate = 0;
				double stepScale = 0;
				float col = 0, fallingWidth = 1, f = 0, inverseStep = 0;
				float rising = 0, falling = 1;
				float upSlope = 0, downSlope = 2 * tickScale;
				float upBias = -1, downBias = -1;
				// Triangle/saw polarity is folded into coefficients; pulse keeps +1.
				float amplitude = 1;
				float gain = 1, peak = 1, high = 1, low = -1;

				KLANG_OSM_INLINE void sync() {
					state = (offset.position - static_cast<unsigned int>(increment.amount)) < threshold ? Up : Down;
				}
				KLANG_OSM_INLINE void coefficients() {
					threshold = breakpoint + (!reverse && fraction > 0);
					phaseFraction = reverse ? fraction * tickScale : 0;
					peakFraction = reverse ? 0 : fraction * tickScale;
					upSlope = 2 * tickScale * rising;
					downSlope = 2 * tickScale * falling;
					upBias = (2 * phaseFraction - f) * rising - amplitude;
					downBias = (f - 2 * phaseFraction) * falling - amplitude;
					peak = amplitude;
					high = 1;
					low = -1;
					if (gain != 1) {
						upSlope *= gain;
						downSlope *= gain;
						upBias *= gain;
						downBias *= gain;
						peak *= gain;
						const float mean = (1 - gain) * (2 * col - 1);
						high = mean + gain;
						low = mean - gain;
					}
					sync();
				}
				// Only called outside the ordinary sub-cycle frequency range. fmod preserves
				// residual phase even when the number of complete turns exceeds double's integers.
				unsigned int wideStep(unsigned int bits);
				KLANG_OSM_INLINE void set(param hz) {
					if (frequency != hz || sampleRate != fs.f) {
						frequency = hz;
						if (sampleRate != fs.f) {
							sampleRate = fs.f;
							stepScale = sampleRate > 0 ? turn / sampleRate : 0;
						}
						const float magnitude = std::fabs(hz.value);
						unsigned int ticks;
						gain = 1;
						if (magnitude < sampleRate) {
							ticks = static_cast<unsigned int>(magnitude * stepScale);
							f = float(ticks) * tickScale;
							inverseStep = f > 0 ? 1.f / f : 0;
						} else {
							std::memcpy(&ticks, &hz.value, sizeof(ticks));
							ticks = wideStep(ticks);
						}
						// A negative frequency that rounds to zero keeps the point-value convention.
						const bool negative = hz < 0 && (ticks != 0 || gain != 1);
						// Reflect q = breakpoint - p only when the quantised direction changes.
						if (reverse != negative) {
							reverse = negative;
							offset.position = static_cast<unsigned int>(breakpoint) - offset.position;
							if (waveform == &StateMachine::saw) {
								amplitude = -amplitude;
								rising = -rising;
								falling = -falling;
							}
						}
						std::memcpy(&increment.amount, &ticks, sizeof(ticks));
						coefficients();
					}
				}
				KLANG_OSM_INLINE void set(param hz, param phase) {
					set(hz);
					offset = phase;
					if (reverse) offset.position = static_cast<unsigned int>(breakpoint) - offset.position;
					phaseOffset = 0;
					sync();
				}
				KLANG_OSM_INLINE void set(param hz, param phase, param duty) {
					set(hz, phase);
					setDuty(duty);
				}
				KLANG_OSM_INLINE void setDuty(param duty) {
					const double width = std::isfinite(duty.value) ? std::clamp(double(duty.value), 0.0, 1.0) : 0.5;
					const double ticks = width * turn;
					const auto whole = static_cast<unsigned long long>(ticks);
					setBreakpoint(whole, float(ticks - whole));
				}
				// Counter-space breakpoint also represents the exact duty=1 endpoint.
				KLANG_OSM_INLINE void setBreakpoint(unsigned long long ticks, float remainder = 0) {
					if (reverse) offset.position += static_cast<unsigned int>(ticks - breakpoint);
					breakpoint = ticks;
					fraction = remainder;
					col = (float(breakpoint) + fraction) * tickScale;
					fallingWidth = (float(4294967296ull - breakpoint) - fraction) * tickScale;
					rising = col > 0 ? amplitude / col : 0;
					falling = fallingWidth > 0 ? amplitude / fallingWidth : 0;
					coefficients();
				}
				KLANG_OSM_INLINE void setOffset(param radians) {
					const unsigned int previous = phaseOffset.position;
					phaseOffset = radians;
					const unsigned int delta = phaseOffset.position - previous;
					offset.position += reverse ? 0u - delta : delta;
					sync();
				}
				KLANG_OSM_INLINE void reset() {
					offset = phaseOffset;
					if (reverse) offset.position = static_cast<unsigned int>(breakpoint) - offset.position;
					sync();
				}
				KLANG_OSM_INLINE State tick() {
					state = State(((state << 1) | (offset.position < threshold)) & 3);
					// Internal phase always advances, so the original forward carry test suffices.
					const bool carry = (offset.position < static_cast<unsigned int>(increment.amount));
					const State transition = State(state | (carry ? 4 : 0));
					offset.position += static_cast<unsigned int>(increment.amount);
					return transition;
				}
				KLANG_OSM_INLINE float output() { return (this->*waveform)(); }

				KLANG_OSM_INLINE float saw() {
					const unsigned int end = offset.position;
					switch (tick()) {
					case Up:
						return float(end) * upSlope + upBias;
					case Down:
						return (float(0xffffffffu - end) + 1.f) * downSlope + downBias;
					// Apply fractional corrections only at edges; ordinary samples use cached biases.
					case UpDown: {
						const float after = (float(end - static_cast<unsigned int>(breakpoint)) * tickScale - peakFraction);
						const float before = (float(static_cast<unsigned int>(increment.amount) - (end - static_cast<unsigned int>(breakpoint))) * tickScale + peakFraction);
						return peak - inverseStep * (before * before * rising + after * after * falling);
					}
					case DownUp: {
						const float after = (float(end) * tickScale + phaseFraction);
						const float before = (float(static_cast<unsigned int>(increment.amount) - end) * tickScale - phaseFraction);
						return -peak + inverseStep * (before * before * falling + after * after * rising);
					}
					case UpDownUp: {
						const unsigned int forwardEnd = end;
						return -(1 - f) * inverseStep * rising * (2 * (float(forwardEnd) * tickScale + phaseFraction) - f + fallingWidth);
					}
					case DownUpDown: {
						const unsigned int forwardEnd = end;
						return (1 - f) * inverseStep * falling * (2 * (float(forwardEnd) * tickScale + phaseFraction) - f - col);
					}
					default:
						return 0;
					}
				}
				KLANG_OSM_INLINE float pulse() {
					const unsigned int end = offset.position;
					switch (tick()) {
					case Up:
						return high;
					case Down:
						return low;
					case UpDown:
						return high - 2 * inverseStep * ((float(end - static_cast<unsigned int>(breakpoint)) * tickScale - peakFraction));
					case DownUp:
						return 2 * inverseStep * ((float(end) * tickScale + phaseFraction)) + low;
					case UpDownUp:
						return high - 2 * inverseStep * fallingWidth;
					case DownUpDown:
						return 2 * inverseStep * col + low;
					default:
						return 0;
					}
				}
			};

			// Keep exceptional-input handling precise while the ordinary setter/sample path
			// retains the host's fast-math settings. Integer argument bits also avoid Clang's
			// no-infinity assumptions on a floating parameter declared in fast-math scope.
			#pragma float_control(precise, on, push)
			#if defined(_MSC_VER)
			__declspec(noinline)
			#elif defined(__GNUC__)
			__attribute__((noinline))
			#endif
			inline unsigned int StateMachine::wideStep(unsigned int bits) {
				if ((bits & 0x7f800000u) == 0x7f800000u || sampleRate <= 0) {
					f = inverseStep = 0;
					gain = 1;
					return 0;
				}
				float hz;
				std::memcpy(&hz, &bits, sizeof(hz));
				const double magnitude = std::fabs(double(hz));
				const double whole = std::floor(magnitude / sampleRate);
				const unsigned int ticks = static_cast<unsigned int>(
					(std::fmod(magnitude, double(sampleRate)) / sampleRate) * turn);
				const double fraction = double(ticks) * tickScale;
				const double width = whole + fraction;
				f = float(ticks) * tickScale;
				inverseStep = float(1 / width);
				gain = float(fraction / width);
				return ticks;
			}
			#pragma float_control(pop)
			/// @cond
			struct Osm : public Oscillator {
				const float _Duty;
				KLANG_OSM_INLINE Osm(StateMachine::Waveform waveform, float duty = 0.f) : _Duty(duty), osm(waveform) {
					osm.setDuty(duty);
					osm.set(frequency);
				}
				using Oscillator::set;
				KLANG_OSM_INLINE void set(param hz) override {
					if (frequency != hz || osm.sampleRate != fs.f) {
						Oscillator::frequency = hz;
						osm.set(hz);
					}
				}
				KLANG_OSM_INLINE void set(param hz, param phase) override {
					Oscillator::frequency = hz;
					Oscillator::position = phase;
					Oscillator::offset = 0;
					osm.set(hz, phase);
				}
				KLANG_OSM_INLINE void set(param hz, param phase, param duty) override {
					set(hz, phase);
					setDuty(duty);
				}
				KLANG_OSM_INLINE void set(param hz, relative phase) override {
					set(hz);
					set(phase);
				}
				KLANG_OSM_INLINE void set(relative phase) override {
					Oscillator::offset = phase * Fast::twoPi;
					osm.setOffset(Oscillator::offset);
				}
				KLANG_OSM_INLINE void setDuty(param duty) { osm.setDuty(duty); }
				KLANG_OSM_INLINE void reset() override {
					Oscillator::position = 0;
					osm.reset();
				}
				KLANG_OSM_INLINE void process() override { out = osm.output(); }

			protected:
				StateMachine osm;
			};
			/// @endcond

			/// Descending sawtooth.
			struct Saw : public Osm {
				KLANG_OSM_INLINE Saw() : Osm(&StateMachine::saw, 0.f) {}
				KLANG_OSM_INLINE void process() override { out = osm.saw(); }
			};
			/// Triangle wave with equal rising and falling half-cycles.
			struct Triangle : public Osm {
				KLANG_OSM_INLINE Triangle() : Osm(&StateMachine::saw, 0.5f) {}
				KLANG_OSM_INLINE void process() override { out = osm.saw(); }
			};
			/// Square wave with 50% high duty.
			struct Square : public Osm {
				KLANG_OSM_INLINE Square() : Osm(&StateMachine::pulse, 0.5f) {}
				KLANG_OSM_INLINE void process() override { out = osm.pulse(); }
			};
			/// Pulse wave with adjustable duty cycle.
			struct Pulse : public Osm {
				KLANG_OSM_INLINE Pulse() : Osm(&StateMachine::pulse, 0.5f) {}
				KLANG_OSM_INLINE void process() override { out = osm.pulse(); }
			};

#undef KLANG_OSM_INLINE
		};

		/// Polynomial antialiasing with an integer phase accumulator.
		namespace PolyBLEP {

#if defined(_MSC_VER)
#define KLANG_BLEP_INLINE __forceinline
#define KLANG_BLEP_COLD __declspec(noinline)
#elif defined(__clang__) || defined(__GNUC__)
#define KLANG_BLEP_INLINE inline __attribute__((always_inline))
#define KLANG_BLEP_COLD __attribute__((noinline))
#else
#define KLANG_BLEP_INLINE inline
#define KLANG_BLEP_COLD
#endif
			/// @cond
			template<bool PULSE>
			struct Polynomial : public Oscillator {
				const float _Duty;
				using Oscillator::set;

				KLANG_BLEP_INLINE explicit Polynomial(float duty) : _Duty(duty) {
					setDuty(duty);
					set(frequency);
				}

				KLANG_BLEP_INLINE void set(param hz) override {
					const unsigned int request = bits(hz.value);
					if (bits(frequency.value) == request && sampleRate == fs.f) return;
					frequency = hz;
					if (sampleRate != fs.f) {
						sampleRate = fs.f;
						ticksPerHz = finite(bits(sampleRate)) && sampleRate > 0 ? turn / sampleRate : 0;
					}
					const float magnitude = finite(request) ? std::fabs(hz.value) : 0;
					const bool audible = magnitude < sampleRate * .5f;
					const double ticks = magnitude < sampleRate ? magnitude * ticksPerHz
						: ticksPerHz > 0 ? std::fmod(double(magnitude), double(sampleRate)) * ticksPerHz : 0;
					const auto advance = static_cast<unsigned int>(ticks < turn ? ticks : 0);
					width = audible ? advance : 0;
					inverseWidth = width ? 1.f / float(width) : 0;
					increment = request >> 31 ? 0u - advance : advance;
					// Bring the remaining harmonics to zero before the fundamental reaches Nyquist.
					gain = audible ? std::clamp((.5f - float(width) * tickScale) * 20.f, 0.f, 1.f)
						: ticksPerHz > 0 ? 0.f : 1.f;
				}

				KLANG_BLEP_INLINE void set(param hz, param phase) override {
					set(hz);
					Oscillator::position = phase;
					Oscillator::offset = 0;
					position = phase;
					offset.position = 0;
				}

				KLANG_BLEP_INLINE void set(param hz, param phase, param duty) override {
					set(hz, phase);
					setDuty(duty);
				}

				KLANG_BLEP_INLINE void set(param hz, relative phase) override {
					set(hz);
					set(phase);
				}

				KLANG_BLEP_INLINE void set(relative phase) override {
					Oscillator::offset = phase * Fast::twoPi;
					offset = Oscillator::offset;
				}

				KLANG_BLEP_INLINE void setDuty(param duty) {
					dutyCycle = finite(bits(duty.value)) ? std::clamp(duty.value, 0.f, 1.f) : .5f;
					const auto ticks = static_cast<unsigned long long>(double(dutyCycle) * turn);
					breakpoint = static_cast<unsigned int>(ticks);
					if constexpr (PULSE) {
						low = dutyCycle == 1 ? 1.f : -1.f;
						narrowDuty = dutyCycle > 0 && dutyCycle < 1.f / 16384;
					}
					else {
						narrowDuty = (dutyCycle > 0 && dutyCycle < 1.f / 16384)
							|| (dutyCycle < 1 && dutyCycle > 1.f - 1.f / 16384);
						rising = dutyCycle > 0 ? 2.f / dutyCycle : 0;
						falling = dutyCycle < 1 ? 2.f / (1 - dutyCycle) : 0;
					}
				}

				KLANG_BLEP_INLINE void reset() override {
					Oscillator::position = 0;
					position.position = 0;
				}

				KLANG_BLEP_INLINE void process() override {
					const unsigned int phase = position.position + offset.position;
					position.position += increment;
					const float mean = PULSE ? 2 * dutyCycle - 1 : 0;
					if (gain == 0) {
						out = mean;
						return;
					}
					float wave;
					if (narrowDuty) wave = integrate(phase);
					else if constexpr (PULSE) {
						wave = (phase < breakpoint ? 1.f : low) + step(phase) - step(phase - breakpoint);
					}
					else if (!breakpoint) {
						const float saw = 1.f - 2 * (float(phase) * tickScale) + step(phase);
						wave = dutyCycle == 0 ? saw : -saw;
					}
					else {
						wave = phase < breakpoint
							? float(phase) * tickScale * rising - 1
							: float(0u - phase) * tickScale * falling - 1;
						// Integrate the step correction at each slope discontinuity.
						wave += (rising + falling) * (float(width) * (tickScale / 6))
							* (corner(phase) - corner(phase - breakpoint));
					}
					out = gain == 1 ? wave : mean + gain * (wave - mean);
				}

			private:
				static constexpr double turn = 4294967296.0;
				static constexpr float tickScale = 1.f / 4294967296.f;
				Fast::Phase position, offset;
				unsigned int increment = 0, width = 0, breakpoint = 0;
				float inverseWidth = 0, dutyCycle = 0, rising = 0, falling = 0, low = -1, sampleRate = 0;
				double ticksPerHz = 0;
				float gain = 1;
				bool narrowDuty = false;

				static KLANG_BLEP_INLINE unsigned int bits(float value) {
					unsigned int result;
					std::memcpy(&result, &value, sizeof(result));
					return result;
				}

				static KLANG_BLEP_INLINE bool finite(unsigned int bits) {
					return (bits & 0x7f800000u) != 0x7f800000u;
				}

				static KLANG_BLEP_INLINE std::int32_t signedDistance(unsigned int distance) {
					std::int32_t result;
					std::memcpy(&result, &distance, sizeof(result));
					return result;
				}

				KLANG_BLEP_INLINE float step(unsigned int distance) const {
					if (distance + width >= 2u * width) return 0;
					const auto ticks = signedDistance(distance);
					const float x = 1.f - std::fabs(float(ticks)) * inverseWidth;
					return ticks < 0 ? x * x : -x * x;
				}

				KLANG_BLEP_INLINE float corner(unsigned int distance) const {
					if (distance + width >= 2u * width) return 0;
					const float x = 1.f - std::fabs(float(signedDistance(distance))) * inverseWidth;
					return x * x * x;
				}

				// Integrate close edges without subtracting large, nearly equal corrections.
				KLANG_BLEP_COLD float integrate(unsigned int phase) const {
					const double center = double(phase) / turn;
					const double duty = dutyCycle;
					const double radius = double(width) / turn;
					if (!width) {
						if constexpr (PULSE) return center < duty ? 1.f : -1.f;
						else return float(center < duty
							? 2 * center / duty - 1 : 2 * (1 - center) / (1 - duty) - 1);
					}
					double sum = 0;
					const auto segment = [&](double start, double length, double from, double to) {
						const double end = start + length;
						for (int side : {-1, 1}) {
							const double a = std::max(start, side < 0 ? -radius : 0.);
							const double b = std::min(end, side < 0 ? 0. : radius);
							if (a >= b) continue;
							const double ka = 1 - std::fabs(a) / radius, kb = 1 - std::fabs(b) / radius;
							const double va = from + (to - from) * ((a - start) / length);
							const double vb = from + (to - from) * ((b - start) / length);
							sum += (b - a) / (6 * radius) * (va * (2 * ka + kb) + vb * (ka + 2 * kb));
						}
					};
					for (int cycle : {-1, 0, 1}) {
						const double start = cycle - center;
						if constexpr (PULSE) {
							segment(start, duty, 1, 1);
							segment(start + duty, 1 - duty, -1, -1);
						}
						else {
							segment(start, duty, -1, 1);
							segment(start + duty, 1 - duty, 1, -1);
						}
					}
					return float(sum);
				}
			};
			/// @endcond

			/// Descending saw with polynomial correction at the wrap.
			struct Saw : public Polynomial<false> {
				KLANG_BLEP_INLINE Saw() : Polynomial(0.f) {}
			};

			/// Triangle with polynomial correction at the slope changes.
			struct Triangle : public Polynomial<false> {
				KLANG_BLEP_INLINE Triangle() : Polynomial(.5f) {}
			};

			/// Square wave with 50% high duty and polynomial edge correction.
			struct Square : public Polynomial<true> {
				KLANG_BLEP_INLINE Square() : Polynomial(.5f) {}
			};

			/// Pulse with adjustable duty and polynomial edge correction.
			struct Pulse : public Polynomial<true> {
				KLANG_BLEP_INLINE Pulse() : Polynomial(.5f) {}
			};

#undef KLANG_BLEP_COLD
#undef KLANG_BLEP_INLINE
		};


		/// Wavetable-based oscillators
		namespace Wavetables {
			/// Sine wave oscillator (wavetable)
			struct Sine : public Wavetable {
				Sine() : Wavetable(Basic::Sine()) {}
			};

			/// Saw wave oscillator (wavetable)
			struct Saw : public Wavetable {
				Saw() : Wavetable(Basic::Saw()) {}
			};
		}
	};

	/// @cond
	namespace detail {
		enum class Response { LowPass, HighPass, BandPass, BandReject };

		// Transform a first- or second-order analogue prototype into digital sections.
		template<int FAMILY, int ORDER, Response SHAPE>
		struct PrototypeFilter : Modifier {
			static_assert(ORDER == 1 || ORDER == 2, "Supported prototype orders are 1 and 2");
			static constexpr bool band = SHAPE == Response::BandPass || SHAPE == Response::BandReject;
			static constexpr int count = band ? ORDER : 1;
			static constexpr float defaultRipple = FAMILY == 1 ? 1 : FAMILY == 2 ? 40 : 0;

			/// Set the edge frequency in Hz for a low-pass or high-pass response.
			void set(param edge) override {
				if constexpr (!band) configure(edge, 0, defaultRipple);
			}

			/// Set the cutoff and ripple in dB, or the two band edges in Hz.
			void set(param first, param second) override {
				if constexpr (band) configure(first, second, defaultRipple);
				else configure(first, 0, second);
			}

			/// Set the two band edges in Hz and the ripple or attenuation in dB.
			void set(param lower, param upper, param ripple) override {
				if constexpr (band) configure(lower, upper, ripple);
			}

			void reset() {
				for (auto& section : sections) section.z1 = section.z2 = 0;
				in = out = 0;
			}

			void process() override {
				double sample = float(in);
				for (auto& section : sections) {
					const double next = section.b0 * sample + section.z1;
					section.z1 = section.b1 * sample - section.a1 * next + section.z2;
					section.z2 = section.b2 * sample - section.a2 * next;
					sample = next;
				}
				out = sample;
			}

		private:
			using Complex = std::complex<double>;

			struct Section {
				double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
				double z1 = 0, z2 = 0;
			};

			Section sections[count];
			float lowerHz = 0, upperHz = 0, rippleDb = 0, sampleRate = 0;

			static bool finite(float value) {
				std::uint32_t bits;
				std::memcpy(&bits, &value, sizeof(bits));
				return (bits & 0x7f800000u) != 0x7f800000u;
			}

			static Complex digital(Complex value) { return (1.0 + value) / (1.0 - value); }

			static std::array<Complex, 2> bandRoots(Complex value, double center, double width) {
				const Complex half = value * (width * .5);
				const Complex root = std::sqrt(half * half - center * center);
				return { half + root, half - root };
			}

			static Section coefficients(Complex pole, Complex otherPole, Complex zero, Complex otherZero) {
				return { 1, -(zero + otherZero).real(), (zero * otherZero).real(),
					-(pole + otherPole).real(), (pole * otherPole).real() };
			}

			void configure(float lower, float upper, float ripple) {
				const float rate = fs;
				if (lower == lowerHz && upper == upperHz && ripple == rippleDb && rate == sampleRate)
					return;
				if (!finite(lower) || !finite(upper) || !finite(ripple) || !finite(rate)
					|| lower <= 0 || lower >= rate * .5f
					|| (band && (upper <= lower || upper >= rate * .5f)))
					return;
				if constexpr (FAMILY != 0)
					if (ripple <= 0 || ripple > 120) return;

				const double diagonal = 1 / root2.d;
				Complex pole(-diagonal, diagonal);
				if constexpr (ORDER == 1) pole = -1;
				double passGain = 1;
				if constexpr (FAMILY != 0) {
					const double epsilon = std::sqrt(std::expm1(double(ripple) * std::log(10.0) / 10));
					const double stretch = std::asinh(FAMILY == 1 ? 1 / epsilon : epsilon) / 2;
					pole = Complex(-std::sinh(stretch), std::cosh(stretch)) * diagonal;
					if constexpr (FAMILY == 1) passGain = std::pow(10.0, -double(ripple) / 20);
					else pole = 1.0 / pole;
				}

				const double edge = std::tan(pi.d * lower / rate);
				const Complex prototypeZero(0, root2.d);
				Section next[count];
				Complex point(1);
				if constexpr (!band) {
					const bool high = SHAPE == Response::HighPass;
					const Complex p = digital(high ? edge / pole : edge * pole);
					Complex z = high ? 1.0 : -1.0;
					if constexpr (FAMILY == 2)
						z = digital(high ? edge / prototypeZero : edge * prototypeZero);
					next[0] = coefficients(p, ORDER == 1 ? Complex{} : std::conj(p),
						z, ORDER == 1 ? Complex{} : std::conj(z));
					if (high) point = -1;
				}
				else {
					const bool reject = SHAPE == Response::BandReject;
					const double high = std::tan(pi.d * upper / rate);
					const double center = std::sqrt(edge * high);
					const double width = high - edge;
					const auto poles = bandRoots(reject ? 1.0 / pole : pole, center, width);
					const auto zeros = bandRoots(reject ? 1.0 / prototypeZero : prototypeZero, center, width);
					for (int i = 0; i < count; i++) {
						const Complex p = digital(poles[i]);
						const Complex other = ORDER == 1 ? digital(poles[1]) : std::conj(p);
						Complex z = reject ? digital(Complex(0, center)) : Complex(1);
						Complex second = reject ? std::conj(z) : Complex(-1);
						if constexpr (FAMILY == 2) {
							z = digital(zeros[i]);
							second = std::conj(z);
						}
						next[i] = coefficients(p, other, z, second);
					}
					if (!reject) point = digital(Complex(0, center));
				}

				// Normalise each section at the pass-band reference frequency.
				const Complex delay = 1.0 / point;
				const Complex delay2 = delay * delay;
				for (auto& section : next) {
					if (std::abs(section.a2) >= 1 || 1 + section.a1 + section.a2 <= 0
						|| 1 - section.a1 + section.a2 <= 0) return;
					const double gain = std::abs(1.0 + section.a1 * delay + section.a2 * delay2)
						/ std::abs(section.b0 + section.b1 * delay + section.b2 * delay2);
					if (!(gain > 0) || !(gain <= std::numeric_limits<double>::max())) return;
					section.b0 *= gain;
					section.b1 *= gain;
					section.b2 *= gain;
				}
				next[0].b0 *= passGain;
				next[0].b1 *= passGain;
				next[0].b2 *= passGain;
				for (int i = 0; i < count; i++) {
					next[i].z1 = sections[i].z1;
					next[i].z2 = sections[i].z2;
					sections[i] = next[i];
				}
				lowerHz = lower;
				upperHz = upper;
				rippleDb = ripple;
				sampleRate = rate;
			}
		};
	}
	/// @endcond


	/// Common audio filters.
	namespace Filters {

		/// Simple DC filter / blocker
		struct DCF : public Modifier {
			float r = 0.995f; // Decay factor (adjustable)
			float z = 0;	  // Filter state (last input)

			void set(param r) override { this->r = r; }

			void process() override {
				out = in - z + r * out;
				z = in;
			}
		};

		/// IIR filter for specified order
		template<int ORDER>
		struct IIR : public Modifier {
			virtual ~IIR() {}

			float a[ORDER] = { }; // Feedback coefficients (a1, a2, ..., aN)
			float y[ORDER] = { }; // Previous outputs (y[n-1], y[n-2], ..., y[n-N])

			template <typename... Coeffs>
			void set(Coeffs... coeffs) {
				static_assert(sizeof...(coeffs) == ORDER, "Incorrect number of coefficients.");
				_set<0>(coeffs...);
			}

			void process() {
				out = in;
				for (size_t i = 0; i < ORDER; ++i)
					out -= a[i] * y[i];

				for (size_t i = ORDER - 1; i > 0; --i)
					y[i] = y[i - 1];
				y[0] = out;
			}

		protected:
			// Helper function to unpack variadic arguments into a[]
			template <size_t index, typename First, typename... Rest>
			void _set(First first, Rest... rest) {
				a[index] = first;
				if constexpr (index + 1 < ORDER)
					_set<index + 1>(rest...);
			}
		};

		// optimised first-order IIR
		template <>
		struct IIR<1> : public Modifier {
			virtual ~IIR() {}

			float a = 1, b = 0; // Feedback coefficients (a1, a2)

			void set(param coeff) {
				a = coeff;
				b = 1.f - a;
			}

			void process() {
				out = in * a + out * b;
			}

			/// Compute the phase offset in seconds at a given frequency
			float phase(float f) const {
				float omega = 2.0f * pi.f * f / fs.f;
				float cos_w = cosf(omega);
				float sin_w = sinf(omega);

				return atan2(b * sin_w, 1.f - b * cos_w) / (2.0f * pi.f * f); // Convert to seconds
			}

			/// Compute the group delay in samples at a given frequency
			float delay(float f) const {
				const float omega = 2.0f * pi.f * f / fs.f;
				const float cos_w = cosf(omega);
				return (1.f - a * a) / (1.f - 2.f * a * cos_w + a * a);
			}
		};

		/// Single-pole (one-pole, one-zero) First Order Filters
		namespace OnePole
		{
			/// Abstract filter class
			struct Filter : Modifier {
				virtual ~Filter() {}

				float f = 0; 		// cutoff f
				//float shelf = 1;	// shelving gain

				float /*a0 = 1*/ a1 = 0, b0 = 1, b1 = 0; //coefficients

				float exp0 = 0;
				//float tan0 = 0;
				float z = 0;	// filter state

				void reset() {
					a1 = 0;
					b0 = 1;
					b1 = 0;
					f = 0;
					z = 0;
				}

				void set(param f) {
					if (Filter::f != f) {
						Filter::f = f;
						init();
					}
				}

				virtual void init() = 0;

				void process() {
					out = b0 * in + b1 * z + a1 * out + DENORMALISE;
					z = in;
				}
			};

			/// Low-pass filter (LPF)
			struct LPF : Filter {
				virtual ~LPF() {}

				void init() {
					const float exp0 = expf(-f * fs.w);
					b0 = 1 - exp0;
					a1 = exp0;
				}

				void process() {
					out = b0 * in + a1 * out + DENORMALISE;
				}

				/// Compute the phase delay in seconds at a given frequency
				float phase(float f) const {
					float omega = 2.0f * pi.f * f / fs.f;
					float cos_w = cosf(omega);
					float sin_w = sinf(omega);

					float real = b0 - a1 * cos_w;
					float imag = -a1 * sin_w;

					float phaseRadians = atan2f(imag, real);
					return phaseRadians / (2.0f * pi.f * f); // Convert to seconds
				}
			};

			/// High-pass filter (HPF)
			struct HPF : Filter {
				virtual ~HPF() {}

				void init() {
					const float exp0 = expf(-f * fs.w);
					b0 = 0.5f * (1.f + exp0);
					b1 = -b0;
					a1 = exp0;
				}
			};
		};

		/// Transposed Direct Form II Biquadratic Filter
		namespace Biquad {

			/// Abstract filter class
			struct Filter : Modifier
			{
				virtual ~Filter() {}

				float f = 0; 	// cutoff/centre f
				float Q = 0;	// Q (resonance)

				float /*a0 = 1*/ a1 = 0, a2 = 0, b0 = 1, b1 = 0, b2 = 0; // coefficients

				float a = 0;		// alpha
				float cos0 = 1;		// cos(omega)
				float sin0 = 0;		// sin(omega)
				float z[2] = { 0 };	// filter state

				/// Reset filter state
				void reset() {
					f = 0;
					Q = 0;
					b0 = 1;
					a1 = a2 = b1 = b2 = 0;
					a = 0;
					z[0] = z[1] = 0;
				}

				/// Set the filter cutoff (default Q)
				void set(param f) { this->set(f, root2.inv); }

				/// Set the filter cutoff and bandwidth
				void set(param f, relative bw) {
					if (bw > 0)
						this->set(f, param(f / bw));
				}

				/// Set the filter cutoff and Q
				void set(param f, param Q) {
					if (Q < 0) // treat negative Q as bandwidth
						Q = f / -Q;

					if (Filter::f != f || Filter::Q != Q) {
						Filter::f = f;
						Filter::Q = Q;

						const float w = f * fs.w;
						cos0 = cosf(w);
						sin0 = sinf(w);

						if (Q < 0.5) Q = 0.5;
						a = sin0 / (2.f * Q);
						this->init();
					}
				}

				virtual void init() = 0;

				/// Apply the biquad filter (Transposed Direct Form II)
				void process() noexcept {
					const float z0 = z[0];
					const float z1 = z[1];
					const float y = b0 * in + z0;
					z[0] = b1 * in - a1 * y + z1;
					z[1] = b2 * in - a2 * y;
					out = y;
				}

				/// Return the phase offset for the specified frequency (in seconds)
				float phase(float f) const
				{
					float omega = 2.0f * pi.f * f / fs.f;
					float cos_w = std::cos(omega);
					float sin_w = std::sin(omega);

					float real = b0 + b1 * cos_w + b2 * cos(2 * omega);// -(a1 * cos_w + a2 * cos(2 * omega));
					float imag =      b1 * sin_w + b2 * sin(2 * omega);// -(a1 * sin_w + a2 * sin(2 * omega));
					float phaseRadians = std::atan2(-imag, real);

					real = 1 + (a1 * cos_w + a2 * cos(2 * omega));
					imag = (a1 * sin_w + a2 * sin(2 * omega));

					phaseRadians -= std::atan2(-imag, real);
					return phaseRadians / (2.0f * pi.f * f); // Convert to seconds
				}

				/// Return the group delay for the specified frequency (in samples)
				float delay(float f) const
				{
					float omega = 2.0f * pi.f * f / fs.f;
					float cos_w = std::cos(omega);
					float sin_w = std::sin(omega);

					// Compute transfer function components
					float R = b0 + b1 * cos_w + b2 * cos(2 * omega) - (a1 * cos_w + a2 * cos(2 * omega));
					float I =      b1 * sin_w + b2 * sin(2 * omega) - (a1 * sin_w + a2 * sin(2 * omega));

					// Compute phase response
					//float phaseRadians = std::atan2(I, R);

					// Compute the derivative of phase (group delay)
					float dR_dOmega = -b1 * sin_w - 2 * b2 * sin(2 * omega) + a1 * sin_w + 2 * a2 * sin(2 * omega);
					float dI_dOmega =  b1 * cos_w + 2 * b2 * cos(2 * omega) - a1 * cos_w - 2 * a2 * cos(2 * omega);

					return (R * dI_dOmega - I * dR_dOmega) / (R * R + I * I);
				}
			};

			/// Low-pass filter (LPF)
			struct LPF : Filter {
				virtual ~LPF() {}

				void init() override {
					constant a0 = { 1.f + a };
					a1 = a0.inv * (-2.f * cos0);
					a2 = a0.inv * (1.f - a);

					b2 = b0 = a0.inv * (1.f - cos0) * 0.5f;
					b1 = a0.inv * (1.f - cos0);
				}
			};

			typedef LPF HCF; ///< High-cut filter (HCF)
			typedef LPF HRF; ///< High-reject filter (HRF)

			/// High-pass filter (HPF)
			struct HPF : Filter {
				virtual ~HPF() {}

				void init() {
					constant a0 = { 1.f + a };
					a1 = a0.inv * (-2.f * cos0);
					a2 = a0.inv * (1.f - a);

					b2 = b0 = a0.inv * (1.f + cos0) * 0.5f;
					b1 = a0.inv * -(1.f + cos0);
				}
			};

			typedef HPF LCF; ///< Low-cut filter (LCF)
			typedef HPF LRF; ///< Low-reject filter (LRF)

			/// Band-pass filter (BPF)
			struct BPF : Filter {

				enum Gain {
					ConstantSkirtGain,  ///< Constant Skirt Gain
					ConstantPeakGain    ///< Constant Peak Gain
				};

				/// Set the constant gain mode.
				BPF& operator=(Gain gain) {
					init_gain = gain == ConstantSkirtGain ? &BPF::init_skirt : &BPF::init_peak;
					init();
					return *this;
				}

				using Init = void(BPF::*)(void); ///< @internal
				Init init_gain = &BPF::init_peak; ///< @internal
				void init() { (this->*init_gain)(); } ///< @internal

				/// @internal
				void init_skirt() {
					// constant skirt gain
					constant a0 = { 1.f + a };
					a1 = a0.inv * (-2.f * cos0);
					a2 = a0.inv * (1.f - a);

					b0 = a0.inv * sin0 * 0.5f;
					b1 = 0;
					b2 = -b0;
				}

				/// @internal
				void init_peak() {
					// constant peak gain
					constant a0 = { 1.f + a };
					a1 = a0.inv * (-2.f * cos0);
					a2 = a0.inv * (1.f - a);

					b0 = a0.inv * a;
					b1 = 0;
					b2 = a0.inv * -a;
				}
			};

			/// Band-Reject Filter (BRF)
			struct BRF : Filter {
				void init() {
					constant a0 = { 1.f + a };
					b1 = a1 = a0.inv * (-2.f * cos0);
					a2 = a0.inv * (1.f - a);
					b0 = b2 = a0.inv;
				}
			};

			typedef BRF BSF; ///< Band-stop filter (BSF)

			/// All-pass filter (APF)
			struct APF : Filter {
				param r = 1.f;

				/// Set the filter cutoff (default r)
				void set(param f) { this->set(f, 1.f); }

				/// Set the pole frequency and radius (r)
				void set(param f, param r) {
					if (Filter::f != f || a != r) {
						Filter::f = f;
						a = r;

						const float w = f * fs.w;
						cos0 = cosf(w);
						sin0 = sinf(w);

						init();
					}
				}

				void init() {
					float omega = 2.0f * pi * f / fs;
					float cos0 = cos(omega);

					b0 = a2 = a * a;
					b1 = a1 = (-2.f * a * cos0);
					b2 = 1.f;
				}
			};
		}
		//		}

		/// Butterworth filters with a maximally flat passband.
		namespace Butterworth {
			/// Low-pass filter (LPF).
			template<int ORDER>
			struct LPF : OnePole::Filter {
				virtual ~LPF() {}
			};

			template<>
			struct LPF<1> : OnePole::Filter {
				virtual ~LPF() {}

				void init() {
					const float c = 1.f / tanf(pi * f * fs.inv);
					constant a0 = { 1.f + c };
					b0 = a0.inv;  // b0 == b1
					a1 = (1.f - c) * a0.inv; // = (1-c) / a0
				}
				void process() {
					out = b0 * (in + z) - a1 * out;// +DENORMALISE;
					z = in;
				}
			};

			template<>
			struct LPF<2> : Biquad::Filter {
				void init() {
					constant a0 = { 1.f + a };
					b0 = a0.inv * ((1.f - cos0) / 2.f);
					b1 = a0.inv * (1.f - cos0);
					b2 = a0.inv * ((1.f - cos0) / 2.f);
					a1 = a0.inv * ( - 2.f * cos0);
					a2 = a0.inv * (1.f - a);
				}
			};

			/// High-pass Butterworth filter for prototype order 1 or 2.
			template<int ORDER>
			struct HPF : detail::PrototypeFilter<0, ORDER, detail::Response::HighPass> {};

			/// Band-pass Butterworth filter for prototype order 1 or 2.
			template<int ORDER>
			struct BPF : detail::PrototypeFilter<0, ORDER, detail::Response::BandPass> {};

			/// Band-reject Butterworth filter for prototype order 1 or 2.
			template<int ORDER>
			struct BRF : detail::PrototypeFilter<0, ORDER, detail::Response::BandReject> {};
		};

		/// Chebyshev filters selected by type, with a second-order low-pass prototype.
		template<int TYPE>
		struct Chebyshev {
			static_assert(TYPE == 1 || TYPE == 2, "Chebyshev type must be 1 or 2");

			/// Low-pass Chebyshev response.
			struct LPF : detail::PrototypeFilter<TYPE, 2, detail::Response::LowPass> {};

			/// High-pass Chebyshev response.
			struct HPF : detail::PrototypeFilter<TYPE, 2, detail::Response::HighPass> {};

			/// Band-pass Chebyshev response.
			struct BPF : detail::PrototypeFilter<TYPE, 2, detail::Response::BandPass> {};

			/// Band-reject Chebyshev response.
			struct BRF : detail::PrototypeFilter<TYPE, 2, detail::Response::BandReject> {};
		};
	}

	/// Common audio modifiers.
	namespace Modifiers {
		/// Modal resonator
		struct Modal : public Modifier {
			float a1 = 0, a2 = 0;
			float y1 = 0, y2 = 0;

			float gain = 0.05f;

			// initialise the resonator
			void set(param f, param decay, param gain) {
				set(f, decay);
				this->gain = std::clamp(gain.value * 0.05f, -0.05f, 0.05f);
			}

			void set(param f, param decay) {
				gain = 0.05f;

				constexpr float min_d = 1e-6f;  // Prevents underflow
				constexpr float max_d = 0.9999f;  // Ensures stability

				const float w = f.value * fs.w;
				const float d = std::clamp(std::exp(-pi / (decay * fs)), min_d, max_d);

				a1 = 2.f * d * std::clamp(std::cos(w), -0.9999f, 0.9999f);
				a2 = -d * d;

				y2 = 0;
				y1 = 0;
				in = 0;
				out = 0;
			}

			void input() {
				in *= gain;
			}

			void process() {
				out = in + a1 * y1 + a2 * y2;
				y2 = y1;
				y1 = out;
				in = 0;
			}
		};
	};

	/// Envelope follower (Peak / RMS)
	struct Envelope::Follower : Modifier {

		/// Attack / Release IIR Filter (~Butterworth when attack == release)
		struct AR : Modifier {
			param attack = 0;
			param release = 0;

			param A = 1, R = 1;

			void set(param attack, param release) {
				if (AR::attack != attack || AR::release != release) {
					AR::attack = attack;
					AR::release = release;
					A = 1.f - (attack == 0.f ? 0.f : expf(-1.0f / (fs * attack)));
					R = 1.f - (release == 0.f ? 0.f : expf(-1.0f / (fs * release)));
				}
			}

			void process() {
				const float smoothing = in > out ? A : R;
				(out + smoothing * (in - out)) >> out;
			}
		} ar;

		// Peak / RMS Envelope Follower (default; filter-based)
		Follower() { set(0.01f, 0.1f); }
		void set(param attack, param release) {
			ar.set(attack, release);
		}

		Follower& operator=(klang::Mode mode) {
			_process = (mode == RMS) ? &Follower::rms : &Follower::peak;
			return *this;
		}

		using Process = void(Follower::*)();
		Process _process = &Follower::rms;

		void process() { (this->*_process)(); }

		void peak() { abs(in) >> ar >> out; }
		void rms() { (in * in) >> ar >> sqrt >> out; }

		/// Window-based envelope follower
		template<int WINDOW>
		struct Window : Modifier
		{
			AR ar;
			buffer buffer;
			double sum = 0; // NB: must be 64-bit to avoid rounding errors
			static constexpr constant window = { WINDOW };

			Window() : buffer(WINDOW, 0) {
				set(0.01f, 0.1f);
			}

			void set(param attack, param release) {
				ar.set(attack, release);
			}

			Window& operator=(klang::Mode mode) {
				_process = (mode == RMS) ? &Window::rms : &Window::mean;
				return *this;
			}

			using Process = void(Window::*)();
			Process _process = &Window::rms;

			void process() { (this->*_process)(); }

			void mean() {
				sum -= double(buffer);
				abs(in) >> buffer;
				sum += double(buffer++);
				if (buffer.finished())
					buffer.rewind();
				sum* window.inv >> ar >> out;
			}
			void rms() {
				sum -= double(buffer);
				(in * in) >> buffer;
				sum += double(buffer++);
				if (buffer.finished())
					buffer.rewind();
				signal(sum * window.inv) >> sqrt >> ar >> out;
			}
		};
	};

	struct File {
#if defined(_MSC_VER) && !defined(__clang__)
#define packed __pragma(pack(push,1)) struct __pragma(pack(pop))
#else
#define packed struct __attribute__((packed))
#endif
		struct Format {
			unsigned int channels = 0;
			unsigned int samplerate = 0;
			unsigned int bitrate = 0;
		};

		packed Chunk{
			struct ID {
				char id[4] = { 0 };
				ID() = default;
				ID(const char* id) : id{ id[0], id[1], id[2], id[3] } {}
				bool operator==(const ID& id) const {
					return memcmp(ID::id, id.id, 4) == 0;
				}
				bool operator==(const char* const id) const {
					return memcmp(ID::id, id, 4) == 0;
				}
			} id;
			unsigned int size = 0;

			Chunk() = default;
			Chunk(ID id, unsigned int size = 0) : id(id), size(size) {}
		};

		packed Header : Chunk{
			ID format;

			Header() = default;
			Header(ID id, ID format, unsigned int size = 0) : Chunk(id, size), format(format) {}

			bool isWAV()  const { return id == "RIFF" && format == "WAVE"; }
			bool isAIFF() const { return id == "FORM" && format == "AIFF"; }
		};

		packed WAV{
			Memory memory;

			packed Header : File::Header {
				Header() : File::Header("RIFF", "WAVE") {}
			} *header = nullptr;

			packed Format : Chunk {
				unsigned short AudioFormat;
				unsigned short NumChannels;
				unsigned int   SampleRate;
				unsigned int   ByteRate;
				unsigned short BlockAlign;
				unsigned short BitsPerSample;

				Format() : Chunk("fmt ", sizeof(Format)) {}

				operator File::Format() const { return { NumChannels, SampleRate, BitsPerSample }; }
			} *format = nullptr;

			packed Data : Chunk {
				unsigned char data[1] = { 0 };

				Data() : Chunk("data") {}
			} *data = nullptr;

			// use internal memory
			bool load(const char* path) {
				memory.load(path);
				return load();
			}

			// use external memory
			bool load(Memory& memory) {
				WAV::memory = &memory;
				return load();
			}

			bool load() {
				if (!memory.ptr)
					return false;
				memory.rewind();

				// header
				header = (Header*)memory.ptr;
				if (!header->isWAV())
					return false;
				memory.skip(sizeof(Header));

				// other chunks
				while (!memory.finished()) {
					const Chunk chunk = memory;
					memory.rewind(sizeof(Chunk));
					if (chunk.id == "fmt ")
						format = (Format*)memory.ptr;
					else if (chunk.id == "data") {
						if (memory.ptr + chunk.size > memory.end)
							return false; // corrupt
						data = (Data*)memory.ptr;
					}
					memory.skip(sizeof(Chunk) + chunk.size);
				}
				return true;
			}

			template<typename TYPE, int STEP = 1>
			inline static void decode(float* buffer, const TYPE* data, int length) {
				if constexpr (std::is_floating_point<TYPE>::value) {
					while (length--) {
						*buffer++ = *data;
						data += STEP;
					}
				} else {
					constexpr unsigned int twoComp = 1U << (sizeof(TYPE) * 8 - 1);
					if constexpr (std::numeric_limits<TYPE>::is_signed) {
						constexpr float scale = 1.f / twoComp;
						while (length--) {
							*buffer++ = static_cast<float>(*data) * scale;
							data += STEP;
						}
					} else {
						constexpr float scale = 1.f / ((twoComp << 1) - 1);
						while (length--) {
							*buffer++ = (static_cast<float>(*data) - twoComp) * scale;
							data += STEP;
						}
					}
				}
			}

			bool operator>>(variable::buffer& buffer) {
				if (!header || !format || !data)
					return false;

				buffer.resize(data->size / format->BlockAlign);
				if (format->AudioFormat == 1) {	// PCM (integer)
					if (format->BitsPerSample == 8)
						decode<unsigned char>(buffer.data(), (unsigned char*)data->data, buffer.size); // 8-bit (unsigned)
					else if(format->BitsPerSample == 16)
						decode<signed short>(buffer.data(), (signed short*)data->data, buffer.size); // 16-bit (signed)
					else if(format->BitsPerSample == 32)
						decode<signed int>(buffer.data(), (signed int*)data->data, buffer.size); // 32-bit (signed)
				} else if (format->AudioFormat == 3) {
					if(format->BitsPerSample == 32)
						decode<float>(buffer.data(), (float*)data->data, buffer.size); // 32-bit (float)
				}
				return true;
			}
		};

		//struct AIFF {
		//	struct Binary Extended {
		//		unsigned short exponent;	  // 15-bit exponent + sign bit
		//		unsigned long long mantissa;  // 64-bit mantissa
		//
		//		operator double() const {
		//			uint16_t exp = (exponent >> 8) | (exponent << 8); // Swap bytes (big-endian to host)
		//			const bool sign = exp & 0x8000;		// Extract sign bit
		//			exp &= 0x7FFF;						// Remove sign bit
		//
		//			uint64_t mant = __builtin_bswap64(mantissa); // Convert mantissa (big-endian to host)
		//			if (exp == 0 && mant == 0) return 0.0; // Handle zero case
		//
		//			double fraction = static_cast<double>(mant) / (1ULL << 63); // normalize mantissa (hidden bit)
		//			return (sign ? -fraction : fraction) * std::pow(2.0, exp - 16383);
		//		}
		//	};
		//
		//	struct Binary Header : File::Header {
		//		Header() : File::Header("FORM", "AIFF") {}
		//	};
		//
		//	struct Binary Format : Chunk {
		//		unsigned short numChannels;
		//		unsigned int   numSamplesFrames;
		//		unsigned short sampleSize;
		//		Extended	   sampleRate;
		//
		//		Format() : Chunk("COMM ", sizeof(Format)) { }
		//
		//		operator File::Format() const { return { numChannels, sampleRate, sampleSize }; }
		//	};
		//};
	};

	namespace basic {
		using namespace klang;

		using namespace Generators::Basic;
		using namespace Modifiers;
		using namespace Filters;
		using namespace Filters::Biquad;
	};

	namespace optimised {
		using namespace klang;

		using namespace Generators::Fast;
		using namespace Generators::OSM;
		using namespace Modifiers;
		using namespace Filters;
		using namespace Filters::Biquad;
	};

    /// Bind a live exponent, evaluated once when a base is routed through it.
    /// Example: signal(2.71828) >> pow(vline) >> out;
    template<class OUTPUT, std::enable_if_t<
        std::is_base_of_v<Generic::Output<signal>, OUTPUT> && !std::is_const_v<OUTPUT>, int> = 0>
    inline detail::live_power pow(OUTPUT& exponent) { return {exponent}; }

	namespace minimal {
		using namespace klang;
	};

	//using namespace optimised;
};

#if defined(KLANG_WARNING_SCOPE)
#pragma warning(pop)
#undef KLANG_WARNING_SCOPE
#endif

//using namespace klang;
