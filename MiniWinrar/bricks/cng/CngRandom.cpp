#include "bricks/cng/CngRandom.h"

#include "bricks/cng/CngCommon.h"

namespace mwr
{
namespace cng
{

ErrorCode CngRandom::Fill(MutableByteView out) const
{
    return SystemRandom(out);
}

}  // namespace cng
}  // namespace mwr
