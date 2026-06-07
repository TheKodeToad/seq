#pragma once

template <typename T>
class ScopeGuard {
public:
	explicit ScopeGuard(T func): _func{func} {}

	ScopeGuard(const ScopeGuard &) = delete;

	ScopeGuard(ScopeGuard &&) = delete;

	~ScopeGuard() { _func(); }

private:
	T _func;
};

// AT_SCOPE_END specifies a function to be invoked at the end of the current scope.
#define AT_SCOPE_END(func) ScopeGuard AT_SCOPE_END_VARNAME_(__COUNTER__){func}
#define AT_SCOPE_END_JOIN_(a, b) a##b
#define AT_SCOPE_END_VARNAME_(suffix) AT_SCOPE_END_JOIN_(scope_guard_, suffix)