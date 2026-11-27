#pragma once

#include <cassert>
#include <utility>

namespace seq::misc {
template <typename T>
struct ErrMarker {
	T val;
};

template <typename T>
inline ErrMarker<T> err(T val) {
	return ErrMarker<T>{std::move(val)};
}

// Result represents a success or error value.
// Unlike std::expected, * and -> are not supported.
// FIXME: add specialisation with void rather than using Unit
template <typename TValue, typename TErr>
class [[nodiscard]] Result {
public:
	Result(const TValue &val) : _is_ok{true}, _val{val} {}

	Result(TValue &&val) : _is_ok{true}, _val{std::move(val)} {}

	Result(ErrMarker<TErr> &&err) noexcept : _is_ok{false}, _err{std::move(err.val)} {}

	Result(const Result &other) : _is_ok{other._is_ok} {
		if (_is_ok) {
			_val = other._val;
		} else {
			_err = other._err;
		}
	}

	Result(Result &&other) noexcept : _is_ok(other._is_ok) {
		if (_is_ok) {
			_val = std::move(other._val);
		} else {
			_err = std::move(other._err);
		}
	}

	~Result() {
		if (_is_ok) {
			_val.~TValue();
		} else {
			_err.~TErr();
		}
	}

	Result &operator=(const Result &other) {
		if (other._is_ok) {
			if (_is_ok) {
				_val = other._val;
			} else {
				_err.~TErr();
				new (&_val) TValue{other._val};
			}

			_is_ok = true;
		} else {
			if (!_is_ok) {
				_err = other._err;
			} else {
				_val.~TValue();
				new (&_err) TValue{other._err};
			}

			_is_ok = false;
		}

		return *this;
	}

	Result &operator=(Result &&other) noexcept {
		if (other._is_ok) {
			if (_is_ok) {
				_val = std::move(other._val);
			} else {
				_err.~TErr();
				new (&_val) TValue{std::move(other._val)};
			}

			_is_ok = true;
		} else {
			if (!_is_ok) {
				_err = std::move(other._err);
			} else {
				_val.~TValue();
				new (&_err) TValue{std::move(other._err)};
			}

			_is_ok = false;
		}

		return *this;
	}

	bool is_ok() const {
		return _is_ok;
	}

	TValue &value() {
		assert(is_ok());
		return _val;
	}

	const TValue &value() const {
		assert(is_ok());
		return _val;
	}

	TErr &error() {
		assert(!is_ok());
		return _err;
	}

	const TErr &error() const {
		assert(!is_ok());
		return _err;
	}

private:
	bool _is_ok;
	union {
		TValue _val;
		TErr _err;
	};
};
}
