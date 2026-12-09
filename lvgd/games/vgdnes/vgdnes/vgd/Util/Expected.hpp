#pragma once
namespace vgd
{

template <class T, class E>
class Expected
{
public:
    Expected(const T& value)
        : m_Value(value),
          m_Error(),
          m_HasValue(true)
    {
    }

    Expected(T&& value)
        : m_Value(static_cast<T&&>(value)),
          m_Error(),
          m_HasValue(true)
    {
    }

    static Expected Failure(const E& error)
    {
        Expected result;
        result.m_Error = error;
        result.m_HasValue = false;
        return result;
    }

    static Expected Failure(E&& error)
    {
        Expected result;
        result.m_Error = static_cast<E&&>(error);
        result.m_HasValue = false;
        return result;
    }

    bool HasValue() const
    {
        return m_HasValue;
    }

    explicit operator bool() const
    {
        return m_HasValue;
    }

    T& Value()
    {
        return m_Value;
    }

    const T& Value() const
    {
        return m_Value;
    }

    E& Error()
    {
        return m_Error;
    }

    const E& Error() const
    {
        return m_Error;
    }

private:
    Expected()
        : m_Value(),
          m_Error(),
          m_HasValue(false)
    {
    }

    T m_Value;
    E m_Error;
    bool m_HasValue;
};

template <class E>
class Expected<void, E>
{
public:
    Expected()
        : m_Error(),
          m_HasValue(true)
    {
    }

    static Expected Failure(const E& error)
    {
        Expected result;
        result.m_Error = error;
        result.m_HasValue = false;
        return result;
    }

    static Expected Failure(E&& error)
    {
        Expected result;
        result.m_Error = static_cast<E&&>(error);
        result.m_HasValue = false;
        return result;
    }

    bool HasValue() const
    {
        return m_HasValue;
    }

    explicit operator bool() const
    {
        return m_HasValue;
    }

    E& Error()
    {
        return m_Error;
    }

    const E& Error() const
    {
        return m_Error;
    }

private:
    E m_Error;
    bool m_HasValue;
};

}
