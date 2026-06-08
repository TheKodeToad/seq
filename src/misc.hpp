#pragma once

#include <utility>

struct Unit {};

template <typename T>
class ScopeGuard {
public:
	explicit ScopeGuard(T func) : _func{func} {}

	ScopeGuard(const ScopeGuard &) = delete;

	ScopeGuard(ScopeGuard &&) = delete;

	~ScopeGuard() { _func(); }

	ScopeGuard operator=(const ScopeGuard &) = delete;

	ScopeGuard &operator=(ScopeGuard &&) = delete;

private:
	T _func;
};

// AT_SCOPE_END specifies a function to be invoked at the end of the current scope.
#define AT_SCOPE_END(func) \
	ScopeGuard AT_SCOPE_END_VARNAME_(__COUNTER__) { func }
#define AT_SCOPE_END_JOIN_(a, b)      a##b
#define AT_SCOPE_END_VARNAME_(suffix) AT_SCOPE_END_JOIN_(scope_guard_, suffix)

inline struct {
} opt_none;

// Opt represents an optional value.
// Unlike std::optional, references are supported and the * and -> operators are not.
template <typename T>
class Opt {
public:
	Opt(decltype(opt_none)) : _has_val{false} {}

	Opt(const T &val) : _has_val{true}, _val{val} {}

	Opt(T &&val) : _has_val{true}, _val{std::move(val)} {}

	~Opt() {
		if (_has_val) {
			_val.~T();
		}
	}

	Opt &operator=(const Opt &other) {
		if (other._has_val) {
			if (_has_val) {
				_val = other._val;
			} else {
				new (&_val) T{other._val};
			}

			_has_val = true;
		} else {
			if (_has_val) {
				_val.~T();
			}

			_has_val = false;
		}

		return *this;
	}

	Opt &operator =(Opt &&other) {
		if (other._has_val) {
			if (_has_val) {
				_val = std::move(other._val);
			} else {
				new (&_val) T{std::move(other._val)};
			}

			_has_val = true;
		} else {
			if (_has_val) {
				_val.~T();
			}

			_has_val = false;
		}

		return *this;
	}

	bool present() const {
		return _has_val;
	}

	T &value() {
		assert(present());
		return _val;
	}

	const T &value() const {
		assert(present());
		return _val;
	}

private:
	bool _has_val;
	union {
		T _val;
	};
};

template <typename T>
class Opt<T &> {
public:
	Opt(T &val): _val{&val} {}
	Opt(decltype(opt_none)): _val{nullptr} {}

	bool present() {
		return _val != nullptr;
	}

	T &value() {
		assert(present());
		return *_val;
	}

	const T &value() const {
		assert(present());
		return *_val;
	}

private:
	T *_val;
};

template <typename T>
struct ErrMarker {
	T val;
};

template <typename TValue = Unit, typename TErr = Unit>
class [[nodiscard]] Result {
public:
	Result(const TValue &val) : _is_ok{true}, _val{val} {}

	Result(TValue &&val): _is_ok{true}, _val{std::move(val)} {}

	Result(ErrMarker<TErr> &&err) : _is_ok{false}, _err{std::move(err.val)} {}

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

	Result &operator=(Result &&other) {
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
