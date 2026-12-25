#pragma once

#include <lil/lil.hpp>

namespace lil::detail {

std::unique_ptr<Index> makeMapIndex();
std::unique_ptr<Index> makeStudentIndex();

#ifdef LIL_HAS_ALEX
std::unique_ptr<Index> makeAlexIndex();
#endif

std::unique_ptr<Index> makeBTreeIndex();

} // namespace lil::detail
