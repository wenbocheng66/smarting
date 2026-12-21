#ifndef __DISPLAY_H
#define __DISPLAY_H

#include "stm32f10x.h"
#include "dht11.h"

void Display_Init( void );
void Display_Task( void *pvParameters );
void Display_NextPage( void );
void Display_SetPage( uint8_t page );
uint8_t Display_GetPage( void );
void Display_SetReading( const DHT11_Data_TypeDef *data );

#endif /* __DISPLAY_H */
