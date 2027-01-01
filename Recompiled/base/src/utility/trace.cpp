#include "trace.h"

bool g_log_enabled = false;

void trace_obj::enter() const
{
    std::cout << std::string(m_indent, '\t') << "--> " << m_func_name;
    ++m_indent;
}

void trace_obj::leave() const
{
    --m_indent;
    std::cout << std::string(m_indent, '\t') << "<-- " << m_func_name << '\n';
}
