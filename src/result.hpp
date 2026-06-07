#pragma once

#include <cassert>
#include <utility>

struct Unit {};

template <typename T>
struct ErrMarker {
	T val;
};

template <typename TValue = Unit, typename TErr = Unit>
class [[nodiscard]] Result {
public:
	Result(TValue val) : _is_ok{true}, _val{std::move(val)} {}

	Result(ErrMarker<TErr> err) : _is_ok{false}, _err{std::move(err.val)} {}

	Result(const Result &other) : _is_ok{other._is_ok} {
		if (_is_ok) {
			_val = other._val;
		} else {
			_err = other._err;
		}
	}

	Result(Result &&other) : _is_ok(other._is_ok) {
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

	bool ok() const {
		return _is_ok;
	}

	TValue &value() {
		assert(ok());
		return _val;
	}

	const TValue &value() const {
		assert(ok());
		return _val;
	}

	TErr &error() {
		assert(!ok());
		return _err;
	}

	const TErr &error() const {
		assert(!ok());
		return _err;
	}

	Result &operator=(const Result &other) {
		if (other._is_ok) {
			if (!_is_ok) {
				_err.~TErr();
			}
			_val = other._val;
		} else {
			if (_is_ok) {
				_val.~TValue();
			}
			_err = other._err;
		}
	}

	Result &operator=(Result &&other) {
		if (other._is_ok) {
			if (!_is_ok) {
				_err.~TErr();
			}
			_val = std::move(other._val);
		} else {
			if (_is_ok) {
				_val.~TValue();
			}
			_err = std::move(other._err);
		}
	}

private:
	bool _is_ok;
	union {
		TValue _val;
		TErr _err;
	};
};

template <typename T>
inline ErrMarker<T> err(T val) {
	return ErrMarker<T>{std::move(val)};
}
