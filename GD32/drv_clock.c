#include "board.h"

static volatile uint32_t prescaler_a = 0, prescaler_s = 0;

#define BCD2DEC(hex) ((((hex) & 0xF0) >> 4) * 10 + ((hex) & 0x0F))
#define DEC2BCD(dec) ((((dec) / 10) << 4) | ((dec) % 10))

void clock_init(void)
{
    /* enable access to RTC registers in Backup domain */
    rcu_periph_clock_enable(RCU_PMU);
    pmu_backup_write_enable();

    rcu_osci_on(RCU_LXTAL);
    rcu_osci_stab_wait(RCU_LXTAL);
    rcu_rtc_clock_config(RCU_RTCSRC_LXTAL);

    prescaler_s = 0xFF;
    prescaler_a = 0x7F;

    rcu_periph_clock_enable(RCU_RTC);
    rtc_register_sync_wait();
}

void clock_set(struct tm *stm)
{
    rtc_parameter_struct rtc_initpara;
    const uint8_t wday[] = { RTC_SUNDAY, RTC_MONDAY, RTC_TUESDAY, RTC_WEDSDAY, RTC_THURSDAY, RTC_FRIDAY, RTC_SATURDAY };

    if (!stm)
        return;

    rtc_initpara.factor_asyn = prescaler_a;
    rtc_initpara.factor_syn = prescaler_s;
    rtc_initpara.year = DEC2BCD(stm->tm_year - 2000);
    rtc_initpara.day_of_week = wday[stm->tm_wday];
    rtc_initpara.month = DEC2BCD(stm->tm_mon + 1);
    rtc_initpara.date = DEC2BCD(stm->tm_mday);
    rtc_initpara.display_format = RTC_24HOUR;
    rtc_initpara.am_pm = stm->tm_hour < 12 ? RTC_AM : RTC_PM;
    rtc_initpara.hour = DEC2BCD(stm->tm_hour);
    rtc_initpara.minute = DEC2BCD(stm->tm_min);
    rtc_initpara.second = DEC2BCD(stm->tm_sec);

    if (rtc_init(&rtc_initpara) == ERROR) {
        while (1);
    }
}

void clock_get(struct tm *stm)
{
    rtc_parameter_struct rtc_initpara;

    rtc_current_time_get(&rtc_initpara);
    if (!stm)
        return;

    stm->tm_year = BCD2DEC(rtc_initpara.year) + 2000;
    stm->tm_mon = BCD2DEC(rtc_initpara.month) - 1; /* struct tm is 0..11 for month */
    stm->tm_mday = BCD2DEC(rtc_initpara.date);
    stm->tm_wday = rtc_initpara.day_of_week == 6 ? 0 : rtc_initpara.day_of_week + 1;
    stm->tm_hour = BCD2DEC(rtc_initpara.hour);
    stm->tm_min = BCD2DEC(rtc_initpara.minute);
    stm->tm_sec = BCD2DEC(rtc_initpara.second);
}

#if	0 != 0
#include "ff.h"

/*!
    \brief      get fat time
    \param[in]  none
    \param[out] none
    \retval     time value
*/
DWORD get_fattime(void)
{
    struct tm stm = { 0, };

    clock_get(&stm);

    return (DWORD)(stm.tm_year - 80) << 25 | (DWORD)(stm.tm_mon + 1) << 21 | (DWORD)stm.tm_mday << 16 | (DWORD)stm.tm_hour << 11 | (DWORD)stm.tm_min << 5 | (DWORD)stm.tm_sec >> 1;
}
#endif