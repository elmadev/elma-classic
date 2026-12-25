#include "eol/version.h"
#include "main.h"

void test_eol_version() {
    ELMA_ASSERT((eol_version{10, 10, 10, 0} == eol_version{10, 10, 10, 0}));
    ELMA_ASSERT((eol_version{100, 1, 1, 0} > eol_version{10, 10, 10, 0}));
    ELMA_ASSERT((eol_version{1, 100, 1, 0} < eol_version{10, 10, 10, 0}));
    ELMA_ASSERT((eol_version{1, 11, 100, 0} < eol_version{10, 10, 10, 0}));

    ELMA_ASSERT((eol_version{10, 100, 10, 0} > eol_version{10, 10, 10, 0}));
    ELMA_ASSERT((eol_version{10, 1, 100, 0} < eol_version{10, 10, 10, 0}));

    ELMA_ASSERT((eol_version{10, 10, 100, 0} > eol_version{10, 10, 10, 0}));

    ELMA_ASSERT((eol_version{10, 10, 10, 0} == eol_version{10, 10, 10, 0}));
    ELMA_ASSERT((eol_version{10, 10, 10, 1} == eol_version{10, 10, 10, 1}));
    ELMA_ASSERT((eol_version{10, 10, 10, 1} < eol_version{10, 10, 10, 0}));
    ELMA_ASSERT((eol_version{10, 10, 10, 2} > eol_version{10, 10, 10, 1}));

    ELMA_ASSERT(static_cast<std::string>(eol_version{1, 2, 3, 4}) == "1.2.3.beta4");
    ELMA_ASSERT(static_cast<std::string>(eol_version{1, 2, 3, 0}) == "1.2.3");
}
