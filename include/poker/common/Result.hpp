#pragma once

#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>

namespace poker::common
{
    /// Holds either a value of type T or an error of type E.
    ///
    /// Used for expected business-rule failures (DECISIONS.md D-01); exceptions
    /// are reserved for programmer errors. Accessing the wrong alternative is a
    /// programmer error and throws std::logic_error.
    template <typename T, typename E>
    class Result
    {
    public:
        [[nodiscard]] static Result success(T value)
        {
            return Result(std::in_place_index<0>, std::move(value));
        }

        [[nodiscard]] static Result failure(E error)
        {
            return Result(std::in_place_index<1>, std::move(error));
        }

        [[nodiscard]] bool hasValue() const noexcept { return data_.index() == 0; }
        [[nodiscard]] explicit operator bool() const noexcept { return hasValue(); }

        [[nodiscard]] const T& value() const&
        {
            requireValue();
            return std::get<0>(data_);
        }

        [[nodiscard]] T& value() &
        {
            requireValue();
            return std::get<0>(data_);
        }

        [[nodiscard]] T&& value() &&
        {
            requireValue();
            return std::get<0>(std::move(data_));
        }

        [[nodiscard]] const E& error() const&
        {
            if (hasValue())
            {
                throw std::logic_error("Result::error() called on a successful result");
            }
            return std::get<1>(data_);
        }

        [[nodiscard]] T valueOr(T fallback) const&
        {
            return hasValue() ? std::get<0>(data_) : std::move(fallback);
        }

    private:
        template <std::size_t Index, typename Arg>
        Result(std::in_place_index_t<Index> tag, Arg&& arg)
            : data_(tag, std::forward<Arg>(arg))
        {
        }

        void requireValue() const
        {
            if (!hasValue())
            {
                throw std::logic_error("Result::value() called on a failed result");
            }
        }

        std::variant<T, E> data_;
    };

    /// Specialization for operations that succeed without producing a value.
    template <typename E>
    class Result<void, E>
    {
    public:
        [[nodiscard]] static Result success() { return Result(); }
        [[nodiscard]] static Result failure(E error) { return Result(std::move(error)); }

        [[nodiscard]] bool hasValue() const noexcept { return !error_.has_value(); }
        [[nodiscard]] explicit operator bool() const noexcept { return hasValue(); }

        [[nodiscard]] const E& error() const&
        {
            if (hasValue())
            {
                throw std::logic_error("Result::error() called on a successful result");
            }
            return *error_;
        }

    private:
        Result() = default;
        explicit Result(E error) : error_(std::move(error)) {}

        std::optional<E> error_;
    };
}
