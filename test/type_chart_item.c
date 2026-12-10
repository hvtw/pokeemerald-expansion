#include "global.h"
#include "event_data.h"
#include "item.h"
#include "test/test.h"
#include "constants/items.h"

// Hack: Type Chart key item (ItemUseOutOfBattle_TypeChart, ShouldShowTypeEffectiveness).

TEST("Type Chart item: indicators are on only with the item switched on")
{
    u32 hasItem, switchedOn;
    PARAMETRIZE { hasItem = FALSE; switchedOn = FALSE; }
    PARAMETRIZE { hasItem = FALSE; switchedOn = TRUE; }
    PARAMETRIZE { hasItem = TRUE; switchedOn = FALSE; }
    PARAMETRIZE { hasItem = TRUE; switchedOn = TRUE; }

    ClearBag();
    if (hasItem)
        AddBagItem(ITEM_TYPE_CHART, 1);
    if (switchedOn)
        FlagSet(FLAG_TYPE_CHART_ON);
    else
        FlagClear(FLAG_TYPE_CHART_ON);

    EXPECT_EQ(IsTypeChartOn(), hasItem && switchedOn);
}
