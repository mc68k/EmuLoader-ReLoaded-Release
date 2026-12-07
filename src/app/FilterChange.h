// EL_INVALIDATE_FILTER(): a QSortFilterProxyModel subclass filters again. Qt 6.10 deprecates
// invalidateFilter() for begin/endFilterChange(), which older Qt (6.4, the release build's)
// doesn't have; the call stays, without the warning.
#pragma once

#include <QtGlobal>

#define EL_INVALIDATE_FILTER()                                                                  \
    do {                                                                                        \
        QT_WARNING_PUSH                                                                         \
        QT_WARNING_DISABLE_DEPRECATED                                                           \
        invalidateFilter();                                                                     \
        QT_WARNING_POP                                                                          \
    } while (0)
