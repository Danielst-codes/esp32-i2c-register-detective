#include <Arduino.h>
#include <stdio.h>
#include <LiquidCrystal_I2C.h>
#include <Wire.h>




//Mapa de memoria
//Primero el esp32
#define I2C_BASE_ADDR 0x3FF53000

int16_t eje_x = 0;
int16_t eje_y = 0;
int16_t eje_z = 0;

const int ledPin = 2;


//Definimos el sensor, data donde guardamos los datos 
#define I2C_CTR_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0004))
#define I2C_SR_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0008))
#define I2C_DATA_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x001C))
#define I2C_FIFO_CONF_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0018))

//Direccion de la pantalla
#define DIRECCION_LCD 0x27

//Definimos la pantalla
LiquidCrystal_I2C lcd(DIRECCION_LCD, 16, 2);

uint8_t mis_datos[6]; //Definimos cuantos espacio ocupara nuestro array, el resggistyro donde guardamos las cosas 
//Comandos  POR AHORA los qu usamos, faltan los otros comandos 
#define I2C_COMD0_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0X58))
#define I2C_COMD1_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0X5C))
#define I2C_COMD2_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0X60))
#define I2C_COMD3_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0064))
#define I2C_COMD4_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0068))
#define I2C_COMD5_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x006C))
#define I2C_COMD6_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0070))
#define I2C_COMD7_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0074))

#define I2C_SCL_LOW_PERIOD_REG  ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0000))
#define I2C_SCL_HIGH_PERIOD_REG ((volatile uint32_t *)(I2C_BASE_ADDR + 0x0038))

int rango = 1000;


int16_t* I2C_lector_registro(uint8_t slave_addr, uint8_t reg_addr, uint8_t *buffer, uint8_t len){
  *I2C_CTR_REG |= (1<<10);//Reseteamos la maquina 
  *I2C_CTR_REG &= ~(1<<10);

  //limpiamos la cola del comando
  for(int i= 0; i<8;i++){
    *(I2C_COMD0_REG + i) = 0;
  }
  int16_t *datos = (int16_t *)malloc(sizeof(int16_t) * (len/2));
  int time_out = 0;

  // Si la RAM está llena, salimos inmediatamente
    if (datos == NULL) {
        return NULL; 
    }

  *I2C_DATA_REG = (slave_addr <<1); //direccion esclavo escritura
  *I2C_DATA_REG = reg_addr;
  *I2C_DATA_REG = (slave_addr<< 1 | 1);//direccion esclavo para lectura 
  *I2C_COMD0_REG = (1<<31) | (0<<11); //activamos el start, quitando el candado y todos a  
  *I2C_COMD1_REG = (1<<31) | (1<<11) | (1<<10) | (1<<0);  // poenmos a 1 el bit 0 apra decir que es escitura, el 1 para decir que es escritura y el 10 para write 
  *I2C_COMD2_REG = (1<<31) | (1<<11) | (1<<10) | (1<<0); //EL BIT 0 A 1 es para decir que escribimos pero en el esp32 verdad 
  *I2C_COMD3_REG = (1<<31) | (0<<11); //Restart
  *I2C_COMD4_REG = (1<<31) | (1<<11) | (1<<10) | (1<<0);


  *(I2C_COMD5_REG) = (1<<31) | (2<<11) | (0<<8) | (len - 1); //Metemos todos los bits en el comnd5   
  *(I2C_COMD6_REG) = (1<<31) | (2<<11) | (1<<8) | 1; //Activamos el nack 
  *(I2C_COMD7_REG) = (1<<31) | (3<<11);//STOP

  *I2C_CTR_REG |= (1<<5); //activamos

  // Espera a que BUS_BUSY suba a 1 (transacción empezó)
  while(!(*I2C_SR_REG & (1<<4)) && time_out < rango){
    time_out++;
  }
  
  time_out = 0;
  // Espera a que BUS_BUSY baje a 0 (transacción terminó)
  while(*I2C_SR_REG & (1<<4)){
    time_out++;
    if (time_out > rango){
      Serial.println("Timeout en BUS_BUSY");
      free(datos);
      time_out = 0;
      *I2C_CTR_REG |= (1<<10);
      *I2C_CTR_REG &= ~(1<<10);
      return NULL;
    }
  }
  for (int i = 0; i < len; i++){
    buffer[i] = *I2C_DATA_REG;
  }

  //sacamos los datos
  for (int i = 0; i < (len/2); i++){
   int base = i * 2;
   datos[i] = (buffer[base] <<8 | buffer[base + 1]);
  }
  return datos;
}


void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("Iniciando...");
  
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW); 

  // 1. Arrancamos el bus I2C

  Wire.begin(21, 22);
  delay(1000);

  //Inicamos la pantalla
  lcd.init();
  lcd.backlight(); //encender la luz
  lcd.print("Iniciando");

  Wire.beginTransmission(0x68);
  Wire.write(0x6B);
  Wire.write(0x00);
  Wire.endTransmission();
  lcd.clear();

  
}

void loop() {
  int16_t *datos = I2C_lector_registro(0x68, 0x3B, mis_datos, 6); 

  if (datos != NULL) {
    digitalWrite(ledPin, HIGH);

    eje_x = datos[0];
    eje_y = datos[1];
    eje_z = datos[2];
    free(datos);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("X:");
    lcd.print(eje_x);
    lcd.print(" Y:");
    lcd.print(eje_y);
    lcd.setCursor(0, 1);
    lcd.print("Z:");
    lcd.print(eje_z);
  } else {
    digitalWrite(ledPin, LOW);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Error lectura");
  }

  delay(300);
}
