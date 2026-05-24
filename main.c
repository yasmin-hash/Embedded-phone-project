#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "tm4c123gh6pm.h"

#define LCD_ADDR 0x27
#define LCD_RS 0x01
#define LCD_EN 0x04
#define LCD_BL 0x08

#define PHONE_MAX_LEN 16
#define SIM_BUFFER_SIZE 220
#define SIM_EVENT_SIZE 180

char phoneNumber[PHONE_MAX_LEN + 1];
uint8_t phoneLen = 0;

char simBuffer[SIM_BUFFER_SIZE];
uint16_t simIndex = 0;

char simEventBuffer[SIM_EVENT_SIZE];
uint16_t simEventIndex = 0;

uint8_t callActive = 0;
uint8_t incomingCall = 0;

char keypadMap[4][4] =
{
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

void delay_ms(uint32_t ms)
{
    uint32_t i, j;
    for (i = 0; i < ms; i++)
    {
        for (j = 0; j < 3180; j++)
        {
        }
    }
}

void I2C0_Init(void)
{
    SYSCTL_RCGCI2C_R |= 0x01;
    SYSCTL_RCGCGPIO_R |= 0x02;

    while ((SYSCTL_PRGPIO_R & 0x02) == 0)
    {
    }

    GPIO_PORTB_AFSEL_R |= 0x0C;
    GPIO_PORTB_DEN_R |= 0x0C;
    GPIO_PORTB_ODR_R |= 0x08;
    GPIO_PORTB_AMSEL_R &= ~0x0C;

    GPIO_PORTB_PCTL_R &= ~0x0000FF00;
    GPIO_PORTB_PCTL_R |= 0x00003300;

    I2C0_MCR_R = 0x10;
    I2C0_MTPR_R = 7;
}

void I2C0_WriteByte(uint8_t slaveAddr, uint8_t data)
{
    while (I2C0_MCS_R & 0x01)
    {
    }

    I2C0_MSA_R = (slaveAddr << 1);
    I2C0_MDR_R = data;
    I2C0_MCS_R = 0x07;

    while (I2C0_MCS_R & 0x01)
    {
    }
}

void LCD_Write4Bits(uint8_t data, uint8_t mode)
{
    uint8_t out = data | LCD_BL | mode;

    I2C0_WriteByte(LCD_ADDR, out | LCD_EN);
    delay_ms(1);

    I2C0_WriteByte(LCD_ADDR, out & ~LCD_EN);
    delay_ms(1);
}

void LCD_Send(uint8_t value, uint8_t mode)
{
    LCD_Write4Bits(value & 0xF0, mode);
    LCD_Write4Bits((value << 4) & 0xF0, mode);
}

void LCD_Command(uint8_t cmd)
{
    LCD_Send(cmd, 0);
    delay_ms(2);
}

void LCD_Data(uint8_t data)
{
    LCD_Send(data, LCD_RS);
    delay_ms(1);
}

void LCD_Clear(void)
{
    LCD_Command(0x01);
    delay_ms(2);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    if (row == 0)
    {
        LCD_Command(0x80 + col);
    }
    else
    {
        LCD_Command(0xC0 + col);
    }
}

void LCD_Print(const char *str)
{
    while (*str)
    {
        LCD_Data(*str++);
    }
}

void LCD_PrintFixed(uint8_t row, const char *str)
{
    uint8_t i;

    LCD_SetCursor(row, 0);

    for (i = 0; i < 16; i++)
    {
        if (str[i] != '\0')
        {
            LCD_Data(str[i]);
        }
        else
        {
            LCD_Data(' ');
        }
    }
}

void LCD_PrintUInt(uint32_t num)
{
    char temp[10];
    int8_t i = 0;

    if (num == 0)
    {
        LCD_Data('0');
        return;
    }

    while (num > 0 && i < 10)
    {
        temp[i++] = (num % 10) + '0';
        num /= 10;
    }

    while (i > 0)
    {
        LCD_Data(temp[--i]);
    }
}

void LCD_PrintPhone(void)
{
    uint8_t i;

    LCD_SetCursor(1, 0);

    for (i = 0; i < 16; i++)
    {
        if (i < phoneLen)
        {
            LCD_Data(phoneNumber[i]);
        }
        else
        {
            LCD_Data(' ');
        }
    }
}

void LCD_Init(void)
{
    delay_ms(50);

    LCD_Write4Bits(0x30, 0);
    delay_ms(5);

    LCD_Write4Bits(0x30, 0);
    delay_ms(5);

    LCD_Write4Bits(0x30, 0);
    delay_ms(1);

    LCD_Write4Bits(0x20, 0);
    delay_ms(1);

    LCD_Command(0x28);
    LCD_Command(0x0C);
    LCD_Command(0x06);
    LCD_Clear();
}

void Keypad_Init(void)
{
    SYSCTL_RCGCGPIO_R |= 0x12;

    while ((SYSCTL_PRGPIO_R & 0x12) != 0x12)
    {
    }

    GPIO_PORTB_AMSEL_R &= ~0xF3;
    GPIO_PORTB_AFSEL_R &= ~0xF3;
    GPIO_PORTB_PCTL_R &= ~0xFFFF00FF;

    GPIO_PORTB_DIR_R |= 0x03;
    GPIO_PORTB_DIR_R &= ~0xF0;

    GPIO_PORTB_DEN_R |= 0xF3;
    GPIO_PORTB_PUR_R |= 0xF0;

    GPIO_PORTE_AMSEL_R &= ~0x30;
    GPIO_PORTE_AFSEL_R &= ~0x30;
    GPIO_PORTE_PCTL_R &= ~0x00FF0000;

    GPIO_PORTE_DIR_R |= 0x30;
    GPIO_PORTE_DEN_R |= 0x30;

    GPIO_PORTB_DATA_R |= 0x03;
    GPIO_PORTE_DATA_R |= 0x30;
}

void Keypad_AllRowsHigh(void)
{
    GPIO_PORTB_DATA_R |= 0x03;
    GPIO_PORTE_DATA_R |= 0x30;
}

void Keypad_SetRowLow(uint8_t row)
{
    Keypad_AllRowsHigh();

    if (row == 0)
    {
        GPIO_PORTB_DATA_R &= ~0x01;
    }
    else if (row == 1)
    {
        GPIO_PORTB_DATA_R &= ~0x02;
    }
    else if (row == 2)
    {
        GPIO_PORTE_DATA_R &= ~0x10;
    }
    else
    {
        GPIO_PORTE_DATA_R &= ~0x20;
    }
}

char Keypad_GetKey(void)
{
    uint8_t row, col;
    uint8_t colData;

    for (row = 0; row < 4; row++)
    {
        Keypad_SetRowLow(row);
        delay_ms(2);

        colData = GPIO_PORTB_DATA_R & 0xF0;

        for (col = 0; col < 4; col++)
        {
            if ((colData & (1 << (col + 4))) == 0)
            {
                delay_ms(25);

                while ((GPIO_PORTB_DATA_R & (1 << (col + 4))) == 0)
                {
                }

                Keypad_AllRowsHigh();
                return keypadMap[row][col];
            }
        }
    }

    Keypad_AllRowsHigh();
    return 0;
}

void Buzzer_Init(void)
{
    SYSCTL_RCGCGPIO_R |= 0x10;

    while ((SYSCTL_PRGPIO_R & 0x10) == 0)
    {
    }

    GPIO_PORTE_AMSEL_R &= ~0x01;
    GPIO_PORTE_AFSEL_R &= ~0x01;
    GPIO_PORTE_PCTL_R &= ~0x0000000F;
    GPIO_PORTE_DIR_R |= 0x01;
    GPIO_PORTE_DEN_R |= 0x01;
    GPIO_PORTE_DATA_R &= ~0x01;
}

void Buzzer_Beep(uint32_t time_ms)
{
    GPIO_PORTE_DATA_R |= 0x01;
    delay_ms(time_ms);
    GPIO_PORTE_DATA_R &= ~0x01;
}

void UART3_Init(void)
{
    SYSCTL_RCGCUART_R |= 0x08;
    SYSCTL_RCGCGPIO_R |= 0x04;

    while ((SYSCTL_PRGPIO_R & 0x04) == 0)
    {
    }

    UART3_CTL_R &= ~0x01;

    UART3_IBRD_R = 104;
    UART3_FBRD_R = 11;
    UART3_LCRH_R = 0x70;
    UART3_CC_R = 0x00;

    GPIO_PORTC_AFSEL_R |= 0xC0;
    GPIO_PORTC_DEN_R |= 0xC0;
    GPIO_PORTC_AMSEL_R &= ~0xC0;
    GPIO_PORTC_PCTL_R &= ~0xFF000000;
    GPIO_PORTC_PCTL_R |= 0x11000000;

    UART3_CTL_R = 0x301;
}

uint8_t UART3_Available(void)
{
    return ((UART3_FR_R & 0x10) == 0);
}

char UART3_ReadChar(void)
{
    return (char)(UART3_DR_R & 0xFF);
}

void UART3_SendChar(char c)
{
    while (UART3_FR_R & 0x20)
    {
    }

    UART3_DR_R = c;
}

void UART3_SendString(const char *str)
{
    while (*str)
    {
        UART3_SendChar(*str++);
    }
}

void SIM_ClearRx(void)
{
    while (UART3_Available())
    {
        UART3_ReadChar();
    }
}

void SIM_ClearBuffer(void)
{
    uint16_t i;

    for (i = 0; i < SIM_BUFFER_SIZE; i++)
    {
        simBuffer[i] = 0;
    }

    simIndex = 0;
}

void SIM_ClearEventBuffer(void)
{
    uint16_t i;

    for (i = 0; i < SIM_EVENT_SIZE; i++)
    {
        simEventBuffer[i] = 0;
    }

    simEventIndex = 0;
}

void SIM_AppendBuffer(char c)
{
    if (simIndex < SIM_BUFFER_SIZE - 1)
    {
        simBuffer[simIndex++] = c;
        simBuffer[simIndex] = '\0';
    }
}

void SIM_AppendEventBuffer(char c)
{
    if (simEventIndex < SIM_EVENT_SIZE - 1)
    {
        simEventBuffer[simEventIndex++] = c;
        simEventBuffer[simEventIndex] = '\0';
    }
    else
    {
        SIM_ClearEventBuffer();
    }
}

uint8_t SIM_SendCommandRead(const char *cmd, uint32_t timeout_ms)
{
    uint32_t t = 0;
    char c;

    SIM_ClearBuffer();
    SIM_ClearRx();

    UART3_SendString(cmd);
    UART3_SendString("\r");

    while (t < timeout_ms)
    {
        while (UART3_Available())
        {
            c = UART3_ReadChar();
            SIM_AppendBuffer(c);

            if (strstr(simBuffer, "OK") != 0)
            {
                return 1;
            }

            if (strstr(simBuffer, "ERROR") != 0)
            {
                return 1;
            }

            if (strstr(simBuffer, "+CME ERROR") != 0)
            {
                return 1;
            }

            if (strstr(simBuffer, "NO CARRIER") != 0)
            {
                return 1;
            }

            if (strstr(simBuffer, "BUSY") != 0)
            {
                return 1;
            }

            if (strstr(simBuffer, "NO ANSWER") != 0)
            {
                return 1;
            }

            if (strstr(simBuffer, "NO DIALTONE") != 0)
            {
                return 1;
            }
        }

        delay_ms(1);
        t++;
    }

    return 0;
}

uint8_t SIM_CommandOK(const char *cmd, uint32_t timeout_ms)
{
    SIM_SendCommandRead(cmd, timeout_ms);

    if (strstr(simBuffer, "OK") != 0)
    {
        return 1;
    }

    return 0;
}

uint8_t SIM_WaitAT(void)
{
    uint8_t i;

    for (i = 0; i < 10; i++)
    {
        if (SIM_CommandOK("AT", 1000))
        {
            return 1;
        }

        delay_ms(500);
    }

    return 0;
}

uint8_t SIM_WaitSIMReady(void)
{
    uint8_t i;

    for (i = 0; i < 12; i++)
    {
        SIM_SendCommandRead("AT+CPIN?", 3000);

        if (strstr(simBuffer, "READY") != 0)
        {
            return 1;
        }

        if (strstr(simBuffer, "SIM PIN") != 0)
        {
            LCD_PrintFixed(0, "SIM Needs PIN");
            LCD_PrintFixed(1, "Remove PIN lock");
            delay_ms(2500);
            return 0;
        }

        delay_ms(1000);
    }

    return 0;
}

uint8_t SIM_IsRegistered(void)
{
    SIM_SendCommandRead("AT+CREG?", 3000);

    if (strstr(simBuffer, ",1") != 0)
    {
        return 1;
    }

    if (strstr(simBuffer, ",5") != 0)
    {
        return 1;
    }

    return 0;
}

uint8_t SIM_WaitNetwork(void)
{
    uint8_t i;

    for (i = 0; i < 25; i++)
    {
        LCD_PrintFixed(0, "Searching Net");
        LCD_PrintFixed(1, "Please wait...");

        if (SIM_IsRegistered())
        {
            return 1;
        }

        delay_ms(2000);
    }

    return 0;
}

int SIM_GetCSQ(void)
{
    char *p;
    int value = 0;

    SIM_SendCommandRead("AT+CSQ", 2000);

    p = strstr(simBuffer, "+CSQ:");

    if (p == 0)
    {
        return -1;
    }

    p += 5;

    while (*p == ' ')
    {
        p++;
    }

    if (*p < '0' || *p > '9')
    {
        return -1;
    }

    while (*p >= '0' && *p <= '9')
    {
        value = (value * 10) + (*p - '0');
        p++;
    }

    return value;
}

uint8_t SIM_InitModule(void)
{
    LCD_PrintFixed(0, "SIM800L Boot");
    LCD_PrintFixed(1, "Wait...");
    delay_ms(5000);

    if (!SIM_WaitAT())
    {
        return 0;
    }

    SIM_CommandOK("ATE0", 1000);
    SIM_CommandOK("AT+CMEE=2", 1000);
    SIM_CommandOK("ATX4", 1000);
    SIM_CommandOK("AT+CLIP=1", 1000);
    SIM_CommandOK("AT+COLP=1", 1000);
    SIM_CommandOK("AT+CRC=0", 1000);

    LCD_PrintFixed(0, "Checking SIM");
    LCD_PrintFixed(1, "Please wait");

    if (!SIM_WaitSIMReady())
    {
        return 0;
    }

    if (!SIM_WaitNetwork())
    {
        return 0;
    }

    LCD_PrintFixed(0, "SIM Ready");
    LCD_PrintFixed(1, "Network OK");
    delay_ms(1500);

    SIM_ClearEventBuffer();

    return 1;
}

uint8_t SIM_DialNumber(const char *number)
{
    char cmd[PHONE_MAX_LEN + 6];
    uint8_t i = 0;
    uint8_t j = 0;

    cmd[j++] = 'A';
    cmd[j++] = 'T';
    cmd[j++] = 'D';

    while (number[i] != '\0' && j < sizeof(cmd) - 3)
    {
        cmd[j++] = number[i++];
    }

    cmd[j++] = ';';
    cmd[j] = '\0';

    SIM_SendCommandRead(cmd, 20000);

    if (strstr(simBuffer, "OK") != 0)
    {
        return 1;
    }

    return 0;
}

uint8_t SIM_HangUp(void)
{
    return SIM_CommandOK("ATH", 8000);
}

uint8_t SIM_Answer(void)
{
    return SIM_CommandOK("ATA", 20000);
}

void Phone_ClearNumber(void)
{
    uint8_t i;

    for (i = 0; i <= PHONE_MAX_LEN; i++)
    {
        phoneNumber[i] = 0;
    }

    phoneLen = 0;
}

void Phone_AddChar(char c)
{
    if (phoneLen < PHONE_MAX_LEN)
    {
        phoneNumber[phoneLen] = c;
        phoneLen++;
        phoneNumber[phoneLen] = '\0';
    }
}

void Phone_DeleteChar(void)
{
    if (phoneLen > 0)
    {
        phoneLen--;
        phoneNumber[phoneLen] = '\0';
    }
}

void ShowMainScreen(void)
{
    LCD_PrintFixed(0, "Enter Number:");
    LCD_PrintPhone();
}

void ShowCallScreen(const char *line1, const char *line2)
{
    LCD_PrintFixed(0, line1);
    LCD_PrintFixed(1, line2);
}

void ShowMessageThenMain(const char *line1, const char *line2, uint32_t wait_ms)
{
    LCD_PrintFixed(0, line1);
    LCD_PrintFixed(1, line2);
    delay_ms(wait_ms);

    if (!callActive && !incomingCall)
    {
        ShowMainScreen();
    }
}

void ShowNetworkStatus(void)
{
    int csq;
    uint8_t reg;

    reg = SIM_IsRegistered();
    csq = SIM_GetCSQ();

    if (reg)
    {
        LCD_PrintFixed(0, "Network OK");
    }
    else
    {
        LCD_PrintFixed(0, "No Network");
    }

    LCD_PrintFixed(1, "CSQ:");

    LCD_SetCursor(1, 4);

    if (csq >= 0)
    {
        LCD_PrintUInt((uint32_t)csq);
    }
    else
    {
        LCD_Print("Unknown");
    }

    delay_ms(2500);

    if (!callActive && !incomingCall)
    {
        ShowMainScreen();
    }
}

void SIM_PollEvents(void)
{
    char c;

    while (UART3_Available())
    {
        c = UART3_ReadChar();
        SIM_AppendEventBuffer(c);
    }

    if (strstr(simEventBuffer, "RING") != 0)
    {
        if (!incomingCall && !callActive)
        {
            incomingCall = 1;
            Buzzer_Beep(300);
            ShowCallScreen("Incoming Call", "D=Ans B=Reject");
        }

        SIM_ClearEventBuffer();
    }

    if (strstr(simEventBuffer, "NO CARRIER") != 0)
    {
        callActive = 0;
        incomingCall = 0;
        SIM_ClearEventBuffer();
        ShowMessageThenMain("Call Ended", "", 1500);
    }

    if (strstr(simEventBuffer, "BUSY") != 0)
    {
        callActive = 0;
        incomingCall = 0;
        SIM_ClearEventBuffer();
        ShowMessageThenMain("Line Busy", "", 1500);
    }

    if (strstr(simEventBuffer, "NO ANSWER") != 0)
    {
        callActive = 0;
        incomingCall = 0;
        SIM_ClearEventBuffer();
        ShowMessageThenMain("No Answer", "", 1500);
    }

    if (strstr(simEventBuffer, "NO DIALTONE") != 0)
    {
        callActive = 0;
        incomingCall = 0;
        SIM_ClearEventBuffer();
        ShowMessageThenMain("No Dialtone", "", 1500);
    }
}

void MakeCall(void)
{
    if (phoneLen == 0)
    {
        ShowMessageThenMain("No Number", "Enter first", 1500);
        return;
    }

    if (!SIM_IsRegistered())
    {
        ShowMessageThenMain("No Network", "Check antenna", 2000);
        return;
    }

    LCD_PrintFixed(0, "Dialing...");
    LCD_PrintFixed(1, phoneNumber);

    if (SIM_DialNumber(phoneNumber))
    {
        callActive = 1;
        incomingCall = 0;
        SIM_ClearEventBuffer();
        ShowCallScreen("Calling/In Call", "B=Hang Up");
    }
    else
    {
        callActive = 0;
        incomingCall = 0;

        if (strstr(simBuffer, "BUSY") != 0)
        {
            ShowMessageThenMain("Line Busy", "", 1500);
        }
        else if (strstr(simBuffer, "NO ANSWER") != 0)
        {
            ShowMessageThenMain("No Answer", "", 1500);
        }
        else if (strstr(simBuffer, "NO CARRIER") != 0)
        {
            ShowMessageThenMain("No Carrier", "", 1500);
        }
        else
        {
            ShowMessageThenMain("Call Failed", "Check SIM800L", 2000);
        }
    }
}

void HangUpCall(void)
{
    SIM_HangUp();
    callActive = 0;
    incomingCall = 0;
    SIM_ClearEventBuffer();
    ShowMessageThenMain("Call Ended", "", 1200);
}

void AnswerCall(void)
{
    if (!incomingCall)
    {
        ShowMessageThenMain("No Incoming", "Call", 1200);
        return;
    }

    LCD_PrintFixed(0, "Answering...");
    LCD_PrintFixed(1, "");

    if (SIM_Answer())
    {
        callActive = 1;
        incomingCall = 0;
        SIM_ClearEventBuffer();
        ShowCallScreen("In Call", "B=Hang Up");
    }
    else
    {
        callActive = 0;
        incomingCall = 0;
        SIM_ClearEventBuffer();
        ShowMessageThenMain("Answer Failed", "", 1500);
    }
}

int main(void)
{
    char key;

    Phone_ClearNumber();

    I2C0_Init();
    Keypad_Init();
    Buzzer_Init();
    UART3_Init();
    LCD_Init();

    LCD_PrintFixed(0, "Tiva GSM Phone");
    LCD_PrintFixed(1, "Starting...");
    Buzzer_Beep(200);

    while (!SIM_InitModule())
    {
        LCD_PrintFixed(0, "SIM Error");
        LCD_PrintFixed(1, "Retrying...");
        delay_ms(3000);
    }

    ShowMainScreen();

    while (1)
    {
        SIM_PollEvents();

        key = Keypad_GetKey();

        if (key != 0)
        {
            Buzzer_Beep(70);

            if (callActive)
            {
                if (key == 'B')
                {
                    HangUpCall();
                }
            }
            else if (incomingCall)
            {
                if (key == 'D')
                {
                    AnswerCall();
                }
                else if (key == 'B')
                {
                    HangUpCall();
                }
            }
            else
            {
                if (key >= '0' && key <= '9')
                {
                    Phone_AddChar(key);
                    LCD_PrintPhone();
                }
                else if (key == '*')
                {
                    if (phoneLen == 0)
                    {
                        Phone_AddChar('+');
                    }
                    else
                    {
                        Phone_DeleteChar();
                    }

                    LCD_PrintPhone();
                }
                else if (key == '#')
                {
                    Phone_ClearNumber();
                    LCD_PrintPhone();
                }
                else if (key == 'A')
                {
                    MakeCall();
                }
                else if (key == 'B')
                {
                    HangUpCall();
                }
                else if (key == 'C')
                {
                    ShowNetworkStatus();
                }
                else if (key == 'D')
                {
                    AnswerCall();
                }
            }
        }
    }
}
