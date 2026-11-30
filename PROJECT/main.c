/*
 * JZ01 - HS16P2811, user-confirmed 16MHz / 4T.
 * Complete reviewed HS2811 classic fan profile.
 * Based on the copied FanForge F824 fixed-voltage 7+3 firmware.
 * Standard 188 gear display and S6-common-cathode battery LEDs.
 * Pin8 independent T4PWM: 25kHz target, 35%..97.5% for gears 1..100.
 */
#pragma warning disable 752
#pragma warning disable 373
#include "main.h"

#define u8  unsigned char
#define u16 unsigned int

/* Fixed source section: hardware names and direction macros. */
#define PWM_FAN      PA7
#define FAN_ON       PC4
#define AD_FAN       PC1
#define AD_KEY       PA6
#define MOTOR_PWM    PC3
#define IO_LED_6     PC2
#define CHRG         PA5
#define STDBY        PA4
#define COOL_EN      PC5
#define IO_LED_1     PA0
#define IO_LED_2     PA1
#define IO_LED_3     PA2
#define IO_LED_4     PA3
#define IO_LED_5     PC0

#define IO_OUT_LED_1    TRISA &= 0xFE
#define IO_IN_LED_1     TRISA |= 0x01
#define IO_OUT_LED_2    TRISA &= 0xFD
#define IO_IN_LED_2     TRISA |= 0x02
#define IO_OUT_LED_3    TRISA &= 0xFB
#define IO_IN_LED_3     TRISA |= 0x04
#define IO_OUT_LED_4    TRISA &= 0xF7
#define IO_IN_LED_4     TRISA |= 0x08
#define IO_OUT_LED_5    TRISC &= 0xFE
#define IO_IN_LED_5     TRISC |= 0x01
#define IO_OUT_LED_6    TRISC &= 0xFB
#define IO_IN_LED_6     TRISC |= 0x04

/* Fixed source section: product parameters. */
#define FAN_PWM_TARGET_HZ 250000UL
#define FAN_PWM_PERIOD    63
#define AD_FAN_TARGET_9V         3350
#define AD_FAN_MEASURE_MULTIPLIER 2
#define AD_FAN_ERROR_WINDOW      180
#define AD_FAN_PWM_MIN_COUNT     1
#define AD_FAN_PWM_MAX_COUNT     43
#define AD_FAN_TOO_HIGH    2978 /* Restore FanForge baseline 16V protection. */
/* Consecutive valid overvoltage means; normal resets count. Min 2; F824 baseline 13. */
#define AD_FAN_CONFIRM_COUNT  13
#define FAN_MODE_MIN          1
#define FAN_MODE_MAX          100
#define CHARGE_MAX_GEAR       100

#define AD_BAT_ZERO           15000
#define AD_BAT_LOW            18000
#define AD_BAT_0              15360
#define AD_BAT_5              17920
#define AD_BAT_10             18841
#define AD_BAT_50             19384
#define AD_BAT_80             20122
#define AD_BAT_100            21145
#define AD_BAT_STEP_0_5       640
#define AD_BAT_STEP_5_10      185
#define AD_BAT_STEP_10_50     14
#define AD_BAT_STEP_50_80     25
#define AD_BAT_STEP_80_100    52
#define AD_BAT_MODE_1         272
#define AD_BAT_MODE_25        312
#define AD_BAT_MODE_50        462
#define AD_BAT_MODE_75        571
#define AD_BAT_MODE_100       680
#define AD_BAT_MODE_COOL      571
/* VDD-reference ADC: 0R=0, 6.8k=1658, 20k=2730, released=4095.
 * KEY1: 20k down. KEY2: 0R power/cooling. KEY3: 6.8k up.
 * All contacts are momentary; combination voltages need board data. */
#define AD_KEY1_MIN           2530
#define AD_KEY1_MAX           2930
#define AD_KEY2_MAX           100
#define AD_KEY3_MIN           1458
#define AD_KEY3_MAX           1858

bit time_1ms_flag;
bit time_10ms_flag;
bit time_100ms_flag;
bit time_500ms_flag;
bit low_discharge_5s_flag;
bit discharge_54s_flag;
bit charge_full_25s_flag;
bit charge_active_138s_flag;
bit fan_error_flag;
bit adc_high_rate_flag;
bit YOUWU_COOL;
bit key1_down_flag;
bit key1_short_flag;
bit key1_long_flag;
bit key1_long_one_flag;
bit key2_down_flag;
bit key2_short_flag;
bit key2_long_flag;
bit key2_long_one_flag;
bit KEY1;
bit KEY2;
bit KEY3;
bit key3_down_flag;
bit key3_short_flag;
bit key3_long_flag;
bit key3_long_one_flag;
bit insert_flag;
bit charge_on_flag;
bit charge_max_flag;
bit low_power_flag;
bit adc_bat_ready_flag;
bit ad_fan_ready_flag;
bit ad_key_ready_flag;

u8 fan_mode;
u8 delay_cnt;
u8 time_10ms_cnt;
u8 time_100ms_cnt;
u8 time_500ms_cnt;
u8 low_discharge_5s_cnt;
u8 discharge_54s_cnt;
u8 charge_full_25s_cnt;
u16 charge_active_138s_cnt;
u16 ADCDATA_SUM;
u16 ADC_GROUP_SUM;
u16 ADC_BAT_VALUE;
u16 ADC_BAT_SUM;
u16 AD_FAN_VALUE;
u16 AD_KEY_VALUE;
u8 ADCDATA_COUNT;
u8 ad_channel;
u8 ADC_BAT_COUNT;
u8 too_big_cnt;
u8 adc_timeout_cnt;
u8 PWM_DR;
u8 PWM_CNT;
u8 PWM_DATA_NOW;
u8 t1_subtick_cnt;

u8 Data[4];
u8 key2_click_cnt;
u8 key2_click_time;
u8 charge_num;
u8 charge_led_base;
u8 charge_led_flow;
u8 low_cnt;
u8 wake_guard_cnt;
u8 key1_delay;
u8 key2_delay;
u8 key3_delay;
u8 battery_time_type;

const u8 app_smg[11] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66,
    0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x00
};

void GPIO_Init(void);
void ADC_Init(void);
void timer1_init(void);
void pwm_init(void);
void Init_System(void);
u8 ADC_Sample(void);
void time_flag_deal(void);
void mode_change_show(void);
void mode_change(void);
void show_mode_deal(void);
void KEY_CHECK(void);
void Key_Clear(void);
void KEY_deal(void);
void smg_close(void);
void smg_188_scan(void);
u8 Get_Fin_Val(u16 temp_val);
void AD_fan_deal(void);
void clean_other_time(u8 type);
u8 v_bat_deal(void);
void detect_optional_features(void);
void file_sleep_mode(void);

void interrupt myIsr(void)
{
    if(PAIF)
    {
        PORTA;
        PAIF = 0;
    }
    if(T1IF)
    {
        T1IF = 0;
        T1TH = 0xFE;
        T1TL = 0x70;
        adc_high_rate_flag = 1;
        if(T3PWM3EN && T3REN)
        {
            if(PWM_CNT < 7)
            {
                PWM_CNT++;
            }
            else
            {
                PWM_CNT = 0;
            }
            if(PWM_DR > PWM_CNT)
            {
                T3D3L = PWM_DATA_NOW + 1;
            }
            else
            {
                T3D3L = PWM_DATA_NOW;
            }
        }
        t1_subtick_cnt++;
        if(t1_subtick_cnt >= 10)
        {
            t1_subtick_cnt = 0;
            time_1ms_flag = 1;
            time_10ms_cnt++;
            if(fan_mode || insert_flag || low_cnt || delay_cnt)
            {
                smg_188_scan();
            }
            else
            {
                smg_close();
            }
        }
    }
}

void GPIO_Init(void)
{
    PORTA = 0x00;
    PORTC = 0x00;
    TRISA = 0x7F;
    TRISC = 0x07;
    PAHCON = 0xCF;
    PADCON = 0xFF;
    PCHCON = 0xFF;
    PCDCON = 0xFF;
    PWM_FAN = 0;
    MOTOR_PWM = 0;
    FAN_ON = 0;
    COOL_EN = 0;
    ADPCON = 0x20;
    ADPCON1 = 0x40;
}

void ADC_Init(void)
{
    ADM = 0x9C;
    VREFH = 0x00;
    ADR = 0x40;
    ADCDATA_SUM = 0;
    ADCDATA_COUNT = 0;
    adc_high_rate_flag = 0;
    ADC_GROUP_SUM = 0;
    ad_channel = 2;
    ADC_BAT_VALUE = 0;
    ADC_BAT_SUM = 0;
    ADC_BAT_COUNT = 0;
    adc_bat_ready_flag = 0;
    AD_FAN_VALUE = 0;
    ad_fan_ready_flag = 0;
    AD_KEY_VALUE = 0;
    ad_key_ready_flag = 0;
    too_big_cnt = 0;
    adc_timeout_cnt = 0;
    PWM_DR = 0;
    PWM_CNT = 0;
    PWM_DATA_NOW = 0;
    t1_subtick_cnt = 0;
    battery_time_type = 0xFF;
    charge_led_base = 0;
    charge_led_flow = 0;
    key2_click_cnt = 0;
    key2_click_time = 0;
}

void timer1_init(void)
{
    T1CON = 0x01;
    T1TH = 0xFE;
    T1TL = 0x70;
    T1IF = 0;
    T1IE = 1;
    PEIE = 1;
    GIE = 1;
}

void pwm_init(void)
{
    T3C0 = 0x00;
    T3C2 = 0x00;
    T3C1 = 0x17;
    T3PL = 0x3F;
    T3PH = 0x00;
    PWMSEL = 0xC0;
    PWMSEL1 = 0x00;
    T4C0 = 0x00;
    T4C1 = 0x17;
    T4PH = 0x02;
    T4PL = 0x7F;
    T4DH = 0;
    T4DL = 0;
    T3D3L = 0;
    T3D3H = 0;
    T3PWM3EN = 0;
    T3REN = 0;
}

void Init_System(void)
{
    OPTION = 0x00;
    OSCM = 0x00;
    INTCON = 0x00;
    WDTE = 1;
    PIE1 = 0x00;
    PIR1 = 0x00;
    PIE2 = 0x00;
    PIR2 = 0x00;
    GPIO_Init();
    ADC_Init();
    timer1_init();
    pwm_init();
    T3PWM3EN = 0;
    T3D3L = 0;
    T3D3H = 0;
    T3REN = 0;
    PWM_FAN = 0;
    MOTOR_PWM = 0;
    FAN_ON = 0;
    COOL_EN = 0;
    smg_close();
}

u8 ADC_Sample(void)
{
    u16 ad_temp;
    u8 wait_cnt;
    if(!ADCDATA_COUNT)
    {
        if(ad_channel == 2)
        {
            ADM = 0x9C;
            VREFH = 0x00;
            ADR = 0x40;
            ad_channel = 0;
        }
        else if(ad_channel == 0)
        {
            ADM = 0x95;
            VREFH = 0x00;
            ADR = 0x40;
            ad_channel = 1;
        }
        else if(ad_channel == 1)
        {
            ADM = 0x9D;
            VREFH = 0x03;
            ADR = 0x40;
            ad_channel = 2;
        }
    }
    ADM |= 0x40;
    wait_cnt = 50;
    while(!(ADM & 0x20))
    {
        _NOP();
        _NOP();
        _NOP();
        _NOP();
        if(0 == (--wait_cnt))
        {
            ADM &= 0xBF;
            ADCDATA_COUNT = 0;
            ADCDATA_SUM = 0;
            ADC_GROUP_SUM = 0;
            ad_fan_ready_flag = 0;
            too_big_cnt = 0;
            if(FAN_ON && T3PWM3EN && !delay_cnt)
            {
                if(adc_timeout_cnt < 3) { adc_timeout_cnt++; }
                if(adc_timeout_cnt >= 3)
                {
                    fan_error_flag = 1;
                    fan_mode = 0;
                    COOL_EN = 0;
                    PWM_DR = 0;
                    PWM_DATA_NOW = 0;
                    T4C0 = 0;
                    MOTOR_PWM = 0;
                    T3PWM3EN = 0;
                    T3REN = 0;
                    T3D3L = 0;
                    T3D3H = 0;
                }
            }
            else
            {
                adc_timeout_cnt = 0;
            }
            return 0;
        }
    }
    adc_timeout_cnt = 0;
    ad_temp = ADB;
    ad_temp <<= 4;
    ad_temp |= (ADR & 0x0F);
    ADCDATA_COUNT++;
    if(ADCDATA_COUNT > 4)
    {
        ADCDATA_SUM += ad_temp;
        if((ADCDATA_COUNT & 0x07) == 4)
        {
            ADC_GROUP_SUM += ADCDATA_SUM >> 3;
            ADCDATA_SUM = 0;
        }
    }
    if(ADCDATA_COUNT >= 100)
    {
        ADCDATA_COUNT = 0;
        ADCDATA_SUM = ADC_GROUP_SUM / 12;
        ADC_GROUP_SUM = 0;
        if(ad_channel == 0)
        {
            ADC_BAT_COUNT++;
            ADC_BAT_SUM += ADCDATA_SUM;
            if(ADC_BAT_COUNT >= 16)
            {
                ADC_BAT_COUNT = 0;
                ADC_BAT_VALUE = ADC_BAT_SUM >> 4;
                ADC_BAT_SUM = 0;
                adc_bat_ready_flag = 1;
            }
        }
        else if(ad_channel == 1)
        {
            AD_FAN_VALUE = ADCDATA_SUM;
            ad_fan_ready_flag = 1;
        }
        else if(ad_channel == 2)
        {
            AD_KEY_VALUE = ADCDATA_SUM;
            ad_key_ready_flag = 1;
        }
        ADCDATA_SUM = 0;
    }
    /* Fixed-voltage high-rate limits checked by FanForge:
     * 4095 * 8 = 32760 <= 65535.
     * 4095 * 12 = 49140 <= 65535.
     */
    return 0;
}

void time_flag_deal(void)
{
    if(!time_1ms_flag) { return; }
    time_1ms_flag = 0;
    if(time_10ms_cnt > 9)
    {
        time_10ms_cnt = 0;
        time_10ms_flag = 1;
        time_100ms_cnt++;
        time_500ms_cnt++;
    }
    if(time_100ms_cnt > 9)
    {
        time_100ms_cnt = 0;
        time_100ms_flag = 1;
    }
    if(time_500ms_cnt > 49)
    {
        time_500ms_cnt = 0;
        time_500ms_flag = 1;
        low_discharge_5s_cnt++;
        discharge_54s_cnt++;
        charge_full_25s_cnt++;
        charge_active_138s_cnt++;
    }
    if(low_discharge_5s_cnt > 9)
    {
        low_discharge_5s_cnt = 0;
        low_discharge_5s_flag = 1;
    }
    if(discharge_54s_cnt > 107)
    {
        discharge_54s_cnt = 0;
        discharge_54s_flag = 1;
    }
    if(charge_full_25s_cnt > 49)
    {
        charge_full_25s_cnt = 0;
        charge_full_25s_flag = 1;
    }
    if(charge_active_138s_cnt > 275)
    {
        charge_active_138s_cnt = 0;
        charge_active_138s_flag = 1;
    }
}

void mode_change_show(void)
{
    if(time_500ms_flag)
    {
        time_500ms_flag = 0;
        if(insert_flag && charge_num < 100)
        {
            if(charge_led_flow == 0x1F) { charge_led_flow = charge_led_base; }
            else { charge_led_flow = (charge_led_flow >> 1) | 0x10; }
        }
        if(!insert_flag && fan_mode && charge_num && charge_num <= 20)
        {
            charge_led_flow ^= 0x10;
        }
        if(low_cnt) { low_cnt--; }
    }
}

void mode_change(void)
{
    charge_on_flag = 0;
    charge_max_flag = 0;
    insert_flag = 0;
    if(!CHRG)
    {
        charge_on_flag = 1;
        insert_flag = 1;
    }
    else if(!STDBY)
    {
        charge_max_flag = 1;
        insert_flag = 1;
    }
    if(insert_flag)
    {
        COOL_EN = 0;
        if(fan_mode > CHARGE_MAX_GEAR) { fan_mode = CHARGE_MAX_GEAR; }
    }
    if(fan_error_flag || (!charge_num && !insert_flag))
    {
        fan_mode = 0;
        COOL_EN = 0;
    }
    if(!YOUWU_COOL || !fan_mode) { COOL_EN = 0; }
}

void show_mode_deal(void)
{
    u8 temp_val;
    u8 d0;
    u8 d1;
    u8 d2;
    u8 d3;
    d0 = 0;
    d1 = 0;
    d2 = 0;
    d3 = 0;
    if(fan_mode)
    {
        temp_val = fan_mode;
        d0 = 0x04;
        if(YOUWU_COOL && COOL_EN) { d0 |= 0x08; }
        if(temp_val > 99)
        {
            d0 |= 0x03;
            temp_val -= 100;
        }
        if(fan_mode < 10) { d1 = 0; }
        else { d1 = app_smg[temp_val / 10]; }
        d2 = app_smg[temp_val % 10];
    }
    if((fan_mode || insert_flag || low_cnt) && charge_num)
    {
        d3 = 0x10;
        if(charge_num > 20) { d3 |= 0x08; }
        if(charge_num > 40) { d3 |= 0x04; }
        if(charge_num > 60) { d3 |= 0x02; }
        if(charge_num > 80) { d3 |= 0x01; }
    }
    if(insert_flag && charge_num < 100)
    {
        d3 &= d3 << 1;
        if(charge_led_base != d3)
        {
            charge_led_base = d3;
            charge_led_flow = d3;
        }
        d3 = charge_led_flow;
    }
    else if(!insert_flag && fan_mode && charge_num && charge_num <= 20)
    {
        charge_led_base = 0;
        charge_led_flow &= 0x10;
        d3 = charge_led_flow;
    }
    else
    {
        charge_led_base = 0;
        charge_led_flow = 0;
    }
    GIE = 0;
    Data[0] = d0;
    Data[1] = d1;
    Data[2] = d2;
    Data[3] = d3;
    GIE = 1;
}

void KEY_CHECK(void)
{
    if(KEY1 && !key1_down_flag)
    {
        key1_delay = 0;
    }
    if(!key1_down_flag)
    {
        if(!KEY1 && ++key1_delay > 2)
        {
            key1_down_flag = 1;
            key1_delay = 0;
        }
    }
    else
    {
        if(key1_delay < 250) { key1_delay++; }
        if(!KEY1)
        {
            if((!key1_long_one_flag && key1_delay > 60)
                || (key1_long_one_flag && key1_delay > 6))
            {
                key1_long_flag = 1;
                key1_long_one_flag = 1;
                key1_delay = 0;
            }
        }
        else
        {
            if(!key1_long_one_flag) { key1_short_flag = 1; }
            key1_down_flag = 0;
            key1_long_one_flag = 0;
            key1_delay = 0;
        }
    }
    if(KEY2 && !key2_down_flag)
    {
        key2_delay = 0;
    }
    if(!key2_down_flag)
    {
        if(!KEY2 && ++key2_delay > 2)
        {
            key2_down_flag = 1;
            key2_delay = 0;
        }
    }
    else
    {
        if(key2_delay < 250) { key2_delay++; }
        if(!KEY2)
        {
            if(!key2_long_one_flag && key2_delay > 60)
            {
                key2_long_flag = 1;
                key2_long_one_flag = 1;
                key2_delay = 0;
            }
        }
        else
        {
            if(!key2_long_one_flag) { key2_short_flag = 1; }
            key2_down_flag = 0;
            key2_long_one_flag = 0;
            key2_delay = 0;
        }
    }
    if(KEY3 && !key3_down_flag)
    {
        key3_delay = 0;
    }
    if(!key3_down_flag)
    {
        if(!KEY3 && ++key3_delay > 2)
        {
            key3_down_flag = 1;
            key3_delay = 0;
        }
    }
    else
    {
        if(key3_delay < 250) { key3_delay++; }
        if(!KEY3)
        {
            if((!key3_long_one_flag && key3_delay > 60)
                || (key3_long_one_flag && key3_delay > 6))
            {
                key3_long_flag = 1;
                key3_long_one_flag = 1;
                key3_delay = 0;
            }
        }
        else
        {
            if(!key3_long_one_flag) { key3_short_flag = 1; }
            key3_down_flag = 0;
            key3_long_one_flag = 0;
            key3_delay = 0;
        }
    }
}

void Key_Clear(void)
{
    key1_short_flag = 0;
    key1_long_flag = 0;
    key2_short_flag = 0;
    key2_long_flag = 0;
    key3_short_flag = 0;
    key3_long_flag = 0;
}

void KEY_deal(void)
{
    if(key2_click_cnt)
    {
        if(key2_click_time < 35) { key2_click_time++; }
        else
        {
            key2_click_cnt = 0;
            key2_click_time = 0;
        }
    }
    if(key2_long_flag)
    {
        key2_click_cnt = 0;
        key2_click_time = 0;
        if(fan_mode)
        {
            fan_mode = 0;
            COOL_EN = 0;
        }
        else if(charge_num || insert_flag)
        {
            fan_error_flag = 0;
            fan_mode = FAN_MODE_MIN;
        }
        else { low_cnt = 8; }
    }
    else if(key2_short_flag && fan_mode)
    {
        if(key2_click_cnt)
        {
            key2_click_cnt = 0;
            key2_click_time = 0;
            if(YOUWU_COOL && !insert_flag) { COOL_EN = !COOL_EN; }
        }
        else
        {
            key2_click_cnt = 1;
            key2_click_time = 0;
        }
    }
    if(fan_mode)
    {
        if((key3_short_flag || key3_long_flag) && fan_mode < FAN_MODE_MAX)
        {
            fan_mode++;
        }
        if((key1_short_flag || key1_long_flag) && fan_mode > FAN_MODE_MIN)
        {
            fan_mode--;
        }
    }
    Key_Clear();
}

void smg_close(void)
{
    /* Blank all shared pins before changing output levels and directions. */
    TRISA |= 0x0F;
    TRISC |= 0x05;
    PORTA |= 0x0F;
    PORTC |= 0x01;
}

void smg_188_scan(void)
{
    static u8 cnt_display;
    smg_close();
    cnt_display++;
    TRISA &= 0xF0;
    TRISC &= 0xFE;
    switch(cnt_display)
    {
        case 1:
            if(!(Data[2] & 0x02)) { IO_IN_LED_2; }
            if(!(Data[2] & 0x08)) { IO_IN_LED_3; }
            if(!(Data[2] & 0x20)) { IO_IN_LED_4; }
            if(!(Data[2] & 0x40)) { IO_IN_LED_5; }
            IO_LED_1 = 0;
            break;
        case 2:
            if(!(Data[2] & 0x01)) { IO_IN_LED_1; }
            if(!(Data[1] & 0x02)) { IO_IN_LED_3; }
            if(!(Data[1] & 0x08)) { IO_IN_LED_4; }
            if(!(Data[1] & 0x10)) { IO_IN_LED_5; }
            IO_LED_2 = 0;
            break;
        case 3:
            if(!(Data[2] & 0x04)) { IO_IN_LED_1; }
            if(!(Data[1] & 0x01)) { IO_IN_LED_2; }
            if(!(Data[1] & 0x04)) { IO_IN_LED_4; }
            if(!(Data[1] & 0x20)) { IO_IN_LED_5; }
            IO_LED_3 = 0;
            break;
        case 4:
            if(!(Data[2] & 0x10)) { IO_IN_LED_1; }
            if(!(Data[0] & 0x02)) { IO_IN_LED_2; }
            if(!(Data[0] & 0x01)) { IO_IN_LED_3; }
            if(!(Data[1] & 0x40)) { IO_IN_LED_5; }
            IO_LED_4 = 0;
            break;
        case 5:
            if(!(Data[0] & 0x04)) { IO_IN_LED_2; }
            if(!(Data[0] & 0x08)) { IO_IN_LED_3; }
            IO_LED_5 = 0;
            break;
        case 6:
            if(!(Data[3] & 0x01)) { IO_IN_LED_1; }
            if(!(Data[3] & 0x02)) { IO_IN_LED_2; }
            if(!(Data[3] & 0x04)) { IO_IN_LED_3; }
            if(!(Data[3] & 0x08)) { IO_IN_LED_4; }
            if(!(Data[3] & 0x10)) { IO_IN_LED_5; }
            IO_LED_6 = 0;
            IO_OUT_LED_6;
            cnt_display = 0;
            break;
        default:
            cnt_display = 0;
            break;
    }
}

u8 Get_Fin_Val(u16 temp_val)
{
    u16 fin_val;
    fin_val = AD_FAN_TARGET_9V;
    if(temp_val < fin_val)
    {
        if(fin_val - temp_val > AD_FAN_ERROR_WINDOW)
        {
            return 2;
        }
        return 1;
    }
    if(temp_val - fin_val > AD_FAN_ERROR_WINDOW)
    {
        return 0;
    }
    return 3;
}

void AD_fan_deal(void)
{
    u8 result;
    u16 temp_pbp_val;
    if(!fan_mode || fan_error_flag)
    {
        T4C0 = 0;
        MOTOR_PWM = 0;
        too_big_cnt = 0;
        adc_timeout_cnt = 0;
        ad_fan_ready_flag = 0;
        PWM_DR = 0;
        if(T3PWM3EN || T3REN)
        {
            T3PWM3EN = 0;
            T3REN = 0;
            T3D3L = 0;
            T3D3H = 0;
            PWM_DATA_NOW = 0;
            return;
        }
        PWM_DATA_NOW = 0;
        FAN_ON = 0;
        return;
    }
    if(!FAN_ON)
    {
        too_big_cnt = 0;
        adc_timeout_cnt = 0;
        ad_fan_ready_flag = 0;
        PWM_DR = 0;
        PWM_DATA_NOW = 0;
        FAN_ON = 1;
        return;
    }
    if(!T3PWM3EN || !T3REN)
    {
        PWM_DATA_NOW = AD_FAN_PWM_MIN_COUNT;
        T3D3L = PWM_DATA_NOW;
        T3D3H = 0;
        T3PWM3EN = 1;
        T3REN = 1;
        return;
    }
    /* round(640 * (35% + (fan_mode-1) * 62.5% / 99)), no division. */
    temp_pbp_val = (u16)fan_mode << 2;
    temp_pbp_val += 220;
    if(fan_mode >= 14) { temp_pbp_val++; }
    if(fan_mode >= 39) { temp_pbp_val++; }
    if(fan_mode >= 63) { temp_pbp_val++; }
    if(fan_mode >= 88) { temp_pbp_val++; }
    T4DH = temp_pbp_val >> 8;
    T4DL = temp_pbp_val;
    T4C0 = 0x82;
    if(!ad_fan_ready_flag)
    {
        return;
    }
    ad_fan_ready_flag = 0;
    if(AD_FAN_VALUE > AD_FAN_TOO_HIGH)
    {
        if(too_big_cnt < 255)
        {
            too_big_cnt++;
        }
        if(too_big_cnt >= AD_FAN_CONFIRM_COUNT)
        {
            fan_error_flag = 1;
            fan_mode = 0;
            T4C0 = 0;
            MOTOR_PWM = 0;
            PWM_DR = 0;
            PWM_DATA_NOW = 0;
            T3PWM3EN = 0;
            T3REN = 0;
            T3D3L = 0;
            T3D3H = 0;
            return;
        }
    }
    else
    {
        too_big_cnt = 0;
    }
    temp_pbp_val = AD_FAN_VALUE * AD_FAN_MEASURE_MULTIPLIER;
    result = Get_Fin_Val(temp_pbp_val);
    if(result == 2)
    {
        if(PWM_DATA_NOW < AD_FAN_PWM_MAX_COUNT)
        {
            PWM_DATA_NOW++;
        }
    }
    else if(result == 1)
    {
        if(PWM_DR < 7)
        {
            PWM_DR++;
        }
        else
        {
            PWM_DR = 0;
            if(PWM_DATA_NOW < AD_FAN_PWM_MAX_COUNT)
            {
                PWM_DATA_NOW++;
            }
        }
    }
    else if(result == 0)
    {
        if(PWM_DATA_NOW > AD_FAN_PWM_MIN_COUNT)
        {
            PWM_DATA_NOW--;
        }
    }
    else
    {
        if(PWM_DR > 0)
        {
            PWM_DR--;
        }
        else
        {
            PWM_DR = 7;
            if(PWM_DATA_NOW > AD_FAN_PWM_MIN_COUNT)
            {
                PWM_DATA_NOW--;
            }
        }
    }
    if(PWM_DATA_NOW > AD_FAN_PWM_MAX_COUNT)
    {
        PWM_DATA_NOW = AD_FAN_PWM_MAX_COUNT;
    }
}

void clean_other_time(u8 type)
{
    if(battery_time_type != type)
    {
        charge_active_138s_flag = 0;
        charge_active_138s_cnt = 0;
        charge_full_25s_flag = 0;
        charge_full_25s_cnt = 0;
        discharge_54s_flag = 0;
        discharge_54s_cnt = 0;
        low_discharge_5s_flag = 0;
        low_discharge_5s_cnt = 0;
        battery_time_type = type;
    }
    if(type != 0)
    {
        charge_active_138s_flag = 0;
        charge_active_138s_cnt = 0;
    }
    if(type != 1)
    {
        charge_full_25s_flag = 0;
        charge_full_25s_cnt = 0;
    }
    if(type != 2)
    {
        discharge_54s_flag = 0;
        discharge_54s_cnt = 0;
    }
    if(type != 3)
    {
        low_discharge_5s_flag = 0;
        low_discharge_5s_cnt = 0;
    }
}

u8 v_bat_deal(void)
{
    u16 v_temp;
    u16 ADCDATA_BAT;
    u16 step;
    u8 p_temp;
    v_temp = 0;
    ADCDATA_BAT = ADC_BAT_VALUE * 10;
    step = 0;
    p_temp = 0;
    if(ADCDATA_BAT)
    {
        if(fan_mode)
        {
            if(fan_mode < 40) { ADCDATA_BAT += AD_BAT_MODE_1; }
            else if(fan_mode < 80) { ADCDATA_BAT += AD_BAT_MODE_25; }
            else if(fan_mode < 120) { ADCDATA_BAT += AD_BAT_MODE_50; }
            else if(fan_mode < 160) { ADCDATA_BAT += AD_BAT_MODE_75; }
            else { ADCDATA_BAT += AD_BAT_MODE_100; }
        }
        if(COOL_EN) { ADCDATA_BAT += AD_BAT_MODE_COOL; }
        low_power_flag = (ADCDATA_BAT <= AD_BAT_LOW);
        if(ADCDATA_BAT <= AD_BAT_ZERO)
        {
            fan_mode = 0;
            COOL_EN = 0;
            charge_num = 0;
        }
        if(ADCDATA_BAT >= AD_BAT_100)
        {
            p_temp = 100;
        }
        else if(ADCDATA_BAT >= AD_BAT_80)
        {
            v_temp = AD_BAT_80;
            p_temp = 80;
            step = AD_BAT_STEP_80_100;
        }
        else if(ADCDATA_BAT >= AD_BAT_50)
        {
            v_temp = AD_BAT_50;
            p_temp = 50;
            step = AD_BAT_STEP_50_80;
        }
        else if(ADCDATA_BAT >= AD_BAT_10)
        {
            v_temp = AD_BAT_10;
            p_temp = 10;
            step = AD_BAT_STEP_10_50;
        }
        else if(ADCDATA_BAT >= AD_BAT_5)
        {
            v_temp = AD_BAT_5;
            p_temp = 5;
            step = AD_BAT_STEP_5_10;
        }
        else if(ADCDATA_BAT >= AD_BAT_0)
        {
            v_temp = AD_BAT_0;
            p_temp = 1;
            step = AD_BAT_STEP_0_5;
        }
        while(v_temp < ADCDATA_BAT && p_temp < 100 && step)
        {
            v_temp += step;
            p_temp++;
        }
    }
    if(delay_cnt)
    {
        charge_num = p_temp;
        return p_temp;
    }
    if(insert_flag)
    {
        if(charge_max_flag)
        {
            clean_other_time(1);
            if(charge_full_25s_flag)
            {
                charge_full_25s_flag = 0;
                if(charge_num < 100) { charge_num++; }
            }
        }
        else if(charge_on_flag)
        {
            clean_other_time(0);
            if(charge_active_138s_flag)
            {
                charge_active_138s_flag = 0;
                if(charge_num <= p_temp && charge_num < 99)
                {
                    charge_num++;
                }
            }
        }
    }
    else if(charge_num > p_temp)
    {
        if(low_power_flag)
        {
            clean_other_time(3);
            if(low_discharge_5s_flag)
            {
                low_discharge_5s_flag = 0;
                if(charge_num) { charge_num--; }
            }
        }
        else
        {
            clean_other_time(2);
            if(discharge_54s_flag)
            {
                discharge_54s_flag = 0;
                if(charge_num) { charge_num--; }
            }
        }
    }
    return p_temp;
}

void detect_optional_features(void)
{
    PORTC &= 0xDF;
    TRISC |= 0x20;
    PCHCON &= 0xDF;
    _NOP();
    _NOP();
    _NOP();
    _NOP();
    YOUWU_COOL = COOL_EN ? 0 : 1;
    PCHCON |= 0x20;
    TRISC &= 0xDF;
    COOL_EN = 0;
}

void file_sleep_mode(void)
{
    T4C0 = 0;
    T3PWM3EN = 0;
    T3D3L = 0;
    T3D3H = 0;
    T3REN = 0;
    PWM_FAN = 0;
    MOTOR_PWM = 0;
    FAN_ON = 0;
    COOL_EN = 0;
    smg_close();
    INTCON = 0;
    key1_down_flag = 0;
    key1_short_flag = 0;
    key1_long_flag = 0;
    key1_long_one_flag = 0;
    key2_down_flag = 0;
    key2_short_flag = 0;
    key2_long_flag = 0;
    key2_long_one_flag = 0;
    key3_down_flag = 0;
    key3_short_flag = 0;
    key3_long_flag = 0;
    key3_long_one_flag = 0;
    key3_delay = 0;
    key1_delay = 0;
    key2_delay = 0;
    KEY1 = 1;
    KEY2 = 1;
    KEY3 = 1;
    Data[0] = 0;
    Data[1] = 0;
    Data[2] = 0;
    Data[3] = 0;
    ADCDATA_SUM = 0;
    ADCDATA_COUNT = 0;
    adc_high_rate_flag = 0;
    ADC_GROUP_SUM = 0;
    ad_channel = 2;
    ADC_BAT_VALUE = 0;
    ADC_BAT_SUM = 0;
    ADC_BAT_COUNT = 0;
    adc_bat_ready_flag = 0;
    AD_FAN_VALUE = 0;
    ad_fan_ready_flag = 0;
    AD_KEY_VALUE = 0;
    ad_key_ready_flag = 0;
    too_big_cnt = 0;
    adc_timeout_cnt = 0;
    PWM_DR = 0;
    PWM_CNT = 0;
    PWM_DATA_NOW = 0;
    t1_subtick_cnt = 0;
    battery_time_type = 0xFF;
    charge_led_base = 0;
    charge_led_flow = 0;
    key2_click_cnt = 0;
    key2_click_time = 0;
    PORTA = 0x00;
    PORTC = 0x00;
    TRISA = 0x70;
    TRISC = 0x0A;
    PAHCON = 0xCF;
    PADCON = 0xFF;
    PCHCON = 0xF7;
    PCDCON = 0xFF;
    ADM = 0;
    T1IE = 0;
    T1REN = 0;
    WUACON = 0x70;
    PORTA;
    PAIF = 0;
    PAIE = 1;
    GIE = 1;
    WDTE = 0;
    SLCON = 1;
    asm("clrwdt");
    asm("sleep");
    asm("nop");
    asm("clrwdt");
    WDTE = 1;
    SLCON = 0;
    PAIE = 0;
    WUACON = 0;
    PORTA;
    PAIF = 0;
    Init_System();
    wake_guard_cnt = 20;
}

void main(void)
{
    Init_System();
    fan_mode = 0;
    charge_num = 0;
    low_cnt = 0;
    wake_guard_cnt = 0;
    fan_error_flag = 0;
    COOL_EN = 0;
    YOUWU_COOL = 0;
    KEY1 = 1;
    KEY2 = 1;
    KEY3 = 1;
    delay_cnt = 200;
    Data[0] = 0xFF;
    Data[1] = 0xFF;
    Data[2] = 0xFF;
    Data[3] = 0x1F;
    while(delay_cnt)
    {
        time_flag_deal();
        if(adc_high_rate_flag)
        {
            adc_high_rate_flag = 0;
            ADC_Sample();
            asm("clrwdt");
        }
        if(time_10ms_flag)
        {
            time_10ms_flag = 0;
            delay_cnt--;
            if(adc_bat_ready_flag)
            {
                adc_bat_ready_flag = 0;
                charge_num = v_bat_deal();
            }
            if(delay_cnt == 1)
            {
                detect_optional_features();
            }
        }
    }
    Init_System();
    Data[0] = 0;
    Data[1] = 0;
    Data[2] = 0;
    Data[3] = 0;
    fan_mode = 0;
    COOL_EN = 0;
    wake_guard_cnt = 20;
    mode_change();
    show_mode_deal();
    while(1)
    {
        if(adc_high_rate_flag)
        {
            adc_high_rate_flag = 0;
            asm("clrwdt");
            ADC_Sample();
        }
        time_flag_deal();
        if(time_10ms_flag)
        {
            time_10ms_flag = 0;
            if(ad_key_ready_flag)
            {
                ad_key_ready_flag = 0;
                KEY1 = 1;
                KEY2 = 1;
                KEY3 = 1;
                if(AD_KEY_VALUE >= AD_KEY1_MIN
                   && AD_KEY_VALUE <= AD_KEY1_MAX)
                {
                    KEY1 = 0;
                }
                else if(AD_KEY_VALUE <= AD_KEY2_MAX)
                {
                    KEY2 = 0;
                }
                else if(AD_KEY_VALUE >= AD_KEY3_MIN
                        && AD_KEY_VALUE <= AD_KEY3_MAX)
                {
                    KEY3 = 0;
                }
            }
            KEY_CHECK();
            KEY_deal();
            if(adc_bat_ready_flag)
            {
                adc_bat_ready_flag = 0;
                v_bat_deal();
            }
            mode_change_show();
            mode_change();
            if(wake_guard_cnt) { wake_guard_cnt--; }
            AD_fan_deal();
            show_mode_deal();
        }
        if(time_100ms_flag)
        {
            time_100ms_flag = 0;
            if(!low_cnt && !fan_mode && !insert_flag
               && KEY2 && !wake_guard_cnt
               && !T3PWM3EN && !T3REN && !FAN_ON && !T4REN)
            {
                file_sleep_mode();
            }
        }
    }
}
