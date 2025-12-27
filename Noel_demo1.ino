#include <FastLED.h>

#define BRIGHTNESS 250
#define LED_TYPE UCS1903
#define COLOR_ORDER GRB
#define LED_PIN 5
#define NUM_LEDS 195            // tổng chiều dài dải led
#define starLength 15          //  độ dài 1 dải sao băng
#define timeMode 12           //   mỗi mode 12s
#define defaultTail 5         // độ dài sao băng (chạy trên starLength)
#define defaultSpeed 20      // 20 default
// NOTE: speed sẽ thay đổi dựa theo số chip led, vd : cùng speed 20, 100 led sẽ chạy chậm gấp 10 lần 10 led.
//       1000 led sẽ có độ trễ khoảng 0.8s, tương đương speed max = 1.25 . việc tăng speed vượt quá độ trễ là vô ích.
#define colorJump   4       // bước nhảy chỉ số màu 
#define NUM_MODES   7       // Tổng số chế độ hiện có

CRGB leds[NUM_LEDS];  // khởi tạo đối tượng mảng chứa thông số màu của 1 dải led
                     //  có thể khởi tạo nhiều mảng để điều khiển nhiều dải led cùng lúc. Mỗi dải led ứng với 1 LED_PIN mới trên board

const uint8_t numStar = NUM_LEDS / starLength;
const uint8_t chunk = starLength / 4;  // for mode 4

DEFINE_GRADIENT_PALETTE(lightningGreen) {
    0,   255, 140, 50,    // Deep orange
   64,   255, 100, 30,    // Soft amber-orange
  128,   255, 170, 70,    // Light orange-yellow
  192,   255, 120, 40,    // Rich amber
  255,   255, 140, 50     // Return to deep orange
};
DEFINE_GRADIENT_PALETTE(lightningYellow) {
   0,   140, 255, 50,     // Deep orange (GRB)
   64,   100, 255, 30,    // Soft amber-orange (GRB)
  128,   170, 255, 70,    // Light orange-yellow (GRB)
  192,   120, 255, 40,    // Rich amber (GRB)
  255,   140, 255, 50     // Return to deep orange (GRB)
};

typedef struct _starState {
  uint8_t color;
  uint16_t tail;          // uint16_t  mode 5 sử dụng làm chỉ số chặn dưới
  uint8_t bright;
  uint16_t head;
  int8_t mode;
  uint8_t submode;  
  bool changeColor;
  bool freeze;  // biến freeze có 2 chức năng : đồng bộ hóa kết thúc & control speed.
  bool reverse;
} starState;

typedef struct _starControler {
  int8_t mode;                     // được truyền thông qua các hàm set.
  int8_t oldMode;                  // lưu lại mode cũ để thực hiện các setup cần thiết khi chuyển giao giữa các mode
  uint8_t speed;                   // được truyền thông qua delay()
  uint8_t bright;                  // độ sáng 
  uint8_t color;                   // assign color, khi được kích hoạt : changeColorStar/Strip = false. starContainer[i].color = controler.color
  bool changeTail;                 // có thay đổi độ dài đuôi không ?
  bool changeColorStar;            // thay đổi màu trên phạm vi star
  bool changeColorStrip;           // thay đổi màu trên phạm vi strip
  bool speedBoost;                 // kích hoạt thay đổi tốc độ
  bool phaseSift;                  // kích hoạt lệch pha giữa các star
  uint16_t headPoisition[numStar]; // mảng lưu chỉ số head ban đầu trong star : phục vụ phaseSift mode
  int8_t delayStart[numStar];      // bảng lưu trữ độ trễ xuất phát (0,100)*10 ms. cần được nạp lại vào starContainer sau mỗi chu kỳ tại các mode có đồng bộ hóa kết thúc 
  int8_t   freeze[numStar];        // mảng lưu chỉ số freeze - phục vụ speedBoost mode
  uint8_t  tail[numStar];          // mảng lưu độ dài đuôi sao băng của các star : phục vụ changeTail mode
  uint8_t modeDuration[NUM_MODES];   // thời gian cho mỗi chế độ (tính theo giây)
  bool terminate;                  // tạm dừng animation để truyền các thông số vào các star trong strip
  // freeze sử dụng int8_t thay cho bool để điều khiển tốc độ : 1 - normal, 2,3.. tốc độ chậm gấp 2,3.. lần
} starControler;

starState starContainer[numStar];
starControler controler;

CRGBPalette16 currentPalette;
CRGBPalette16 oldPalette;
TBlendType currentBlending;

bool globalTerminate;         // biến ngắt cục bộ, sử dụng trong toàn bộ chương trình.

void setup() {
  delay(2000);  // power-up safety delay, 3000 in real;
  // Serial.begin(9600);  // arduino nano
  // Serial.begin(115200);  // esp32 
  
  // Cải thiện randomSeed
  #ifdef ESP32
    randomSeed(esp_random());
  #else
    uint32_t seed = 0;
    for(int i=0; i<16; i++) {
      seed += analogRead(A0) + analogRead(A1);
      delayMicroseconds(100);
    }
    randomSeed(seed + millis());
  #endif

  //duplicate để control thêm nhiều dải led khác
  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  FastLED.setBrightness(BRIGHTNESS);

  // thiết lập thông số mặc định ban đầu cho toàn bộ star
  // starDefaultSetup(starContainer);
  uint8_t starIndex = 0;
  for (auto &star : starContainer) {
    star.color         = 20;
    star.tail          = defaultTail;
    star.bright        = 250;
    star.head          = starIndex * starLength;
    star.submode       = 4;
    star.changeColor   = true;       // các biến bool trong MCU vẫn sẽ chiếm 8 bit = uint8_t chứ không phải 1 bit.
    star.freeze        = false;      // biến freeze chỉ có thể được thiết lập từ true->false tại hàm cha.
    star.reverse       = false;
    starIndex++;
  }

  controlerDefaultSetup(controler);         

  currentPalette  = RainbowStripeColors_p;
  currentBlending = LINEARBLEND;
  globalTerminate = false;
}

void loop() {
  performance(starContainer, controler);
}

// công việc của mỗi hàm starAnimation chỉ là thiết lập hoạt ảnh tại mỗi thời điểm nhất định cho 1 star
// sẽ phải có 1 cấu trúc dữ liệu lưu lại trạng thái của các star sau mỗi vòng lặp
void starAnimation(int8_t starIndex, starState &star) {
  if (star.freeze) return;                      // tạm thời đóng băng sao băng
  uint16_t startLed = starIndex * starLength;   // chỉ số bóng đầu tiên của star trong mảng leds[].
  // uint16_t endLed   = (starIndex+1) * starLength-1;    // chỉ số bóng cuối cùng của star trong mảng leds[].
  // setup màu cho 1 hoạt ảnh của sao băng
  switch (star.mode) {
    case 1:
      {                                                                   // mode 1
        uint8_t color = star.color;
        uint8_t bright = star.bright;
        // uint8_t reduce = (star.bright+10)/(star.tail-1);  // tỉ lệ sáng giảm dần của đuôi sao băng, bóng cuối có độ sáng nhỏ hơn 10.
        // uint8_t reduce = 180;            // note: sử dụng reduce gây lỗi độ sáng sao băng tại cuối chu trình 
        float ratio = 0.3;             // tỉ lệ giảm độ sáng
        if(star.tail > 6) ratio = 0.4;
        if(star.tail < 4) ratio = 0.16;
        if (star.submode == 2) {      //  mode 1.2
          star.tail = 1;     
          // reduce = 0;
          ratio = 1;
        }                         
        if (star.submode == 4) ratio = 1;                                 //   mode 1.4 . phần đuôi ko bị làm mờ 
        for (int16_t i = star.head; i > star.head - star.tail; i--) {    //    bug report : sử dụng uint16_t cho i sẽ gây lỗi tại sao băng đầu tiên
          if (startLed <= i && i < startLed+starLength) {
            leds[i] = ColorFromPalette(currentPalette, color, bright, currentBlending);
            // if(i != star.head) reduce = 15;
            // bright -= reduce;
            bright *= ratio ;
            if (star.changeColor) color += colorJump;  // hạn chế ước của 255
          }
        }
        if (star.head - startLed >= star.tail) {
          if (star.submode != 4 || (star.submode == 4 && star.reverse))  // mode 1.4
            leds[star.head - star.tail] = CRGB::Black;                    // làm đen bóng đèn cuối cùng ở đuôi cũ
        }
        if (star.head == startLed + starLength - 1) {  // đầu sao băng chạm tới điểm cuối cùng
          if (star.submode == 3) {                      // mode 1.3
            star.freeze = true; 
            //leds[star.head - star.tail+1] = ColorFromPalette(currentPalette,color,bright,currentBlending);    // fix lỗi : led cuối cùng của đuôi
          }                                                                                                  // star bị tắt khi kết thúc chu trình
          if (star.submode == 4 && !star.reverse) {  // mode 1.4
            star.head = startLed;                     // ở chế độ làm đầy, head được đặt về startLED
            star.reverse = !star.reverse;            // đảo ngược chu trình lấp đây <. dọn dẹp
          }
        }
        star.head++;
        // mode 1.1
        if (star.head == startLed+starLength + star.tail) {      //     Đuôi sao băng chạm tới điểm cuối cùng, kết thúc chu trình rơi,
          star.head = startLed;                                 // đặt lại đầu sao băng về vị trí trên cùng
          if (star.submode == 4 && star.reverse)               // mode 1.4
            star.reverse = !star.reverse;
          if (star.changeColor)
            star.color += 30;
        }
        break;
      }
    // case 2 request unfreeze
    case 2:
      {
        // Biến freeze <. độ sáng đạt tối đa/0 . tạm dừng + đổi màu.
        // Biến reverse đảm nhận việc đảo ngược chu trình sáng dần <-> tối dần (false = sáng dần, true = tối dần)
        if (star.submode == 2) currentBlending = NOBLEND;
        if (star.submode == 1) currentBlending = LINEARBLEND;

        for (int16_t i = startLed; i < startLed+starLength; i++) {
          leds[i] = ColorFromPalette(currentPalette, star.color, star.bright, currentBlending);
        }
        // Serial.print("brightness: ");
        // Serial.println(star.bright);
        if (star.reverse) {
          if (star.bright < 5) {
            star.freeze  = true;             // đã đạt cực tiểu, đóng băng và đảo ngược chu trình
            star.reverse = !star.reverse;   // đảo ngược chu trình.
            star.bright  = 0;
            star.color  += 37;  // đổi màu toàn bộ strip giữa các chu kỳ 
          } else
            star.bright -= 5;  // tối dần
        } else {
          if (star.bright > 250) {
            star.freeze  = true;
            star.reverse = !star.reverse;
            star.bright  = 255;
          } else
            star.bright += 5;
        }
        break;
      }
    // trước và sau khi sử dụng case 3, yêu cầu đặt lại mặc định. (do head, tail và submode bị thay đổi).
    case 3:  // sử dụng 3 biến head, tail, submode để lưu trữ vị trí 3 bóng được bật random
      { 
        uint16_t a, b, c;
        for(uint16_t i= startLed; i<startLed + starLength; i++){
          leds[i] = CRGB::Black;
        }
        do {
          a = random(startLed, startLed + starLength);  
          b = random(startLed, startLed + starLength);
          c = random(startLed, startLed + starLength);
        } while (a == b || b == c || a == c);  // Loop until a, b, and c are different

        if (!star.changeColor) {
          leds[a]    = ColorFromPalette(currentPalette, star.color, star.bright, currentBlending);
          leds[b]    = ColorFromPalette(currentPalette, star.color, star.bright, currentBlending);
          leds[c]    = ColorFromPalette(currentPalette, star.color, star.bright, currentBlending);
        } else {
          leds[a]    = ColorFromPalette(currentPalette, random8(), star.bright, currentBlending);
          leds[b]    = ColorFromPalette(currentPalette, random8(), star.bright, currentBlending);
          leds[c]    = ColorFromPalette(currentPalette, random8(), star.bright, currentBlending);
        }
        break;
      }
    case 4:
      {
        // ----------------------------------
        for (int16_t i = star.head; i < star.head + chunk; i++) {
          leds[i] = ColorFromPalette(currentPalette, star.color, star.bright, currentBlending);
          if (star.changeColor) star.color += colorJump;
        }
        if (!star.reverse) {
          if (star.head > startLed) {
            leds[star.head - 1] = CRGB::Black;
          }
          if (star.head == startLed+starLength - chunk) {
            star.reverse = true;
          } else {
            star.head++;
          }
        } else {
          if (star.head < startLed+starLength - chunk) {
            leds[star.head + chunk] = CRGB::Black;
          }
          if (star.head == startLed) {
            star.reverse = false;
          } else {
            star.head = star.head - 1;
          }
        }
        break;
      }
    // dùng biến tail để lưu trữ mốc vị trí những bóng đã được lấp đầy phía dưới
    case 5:    // trạng thái dừng : khi đạt trạng thái lấp đầy. set freeze = true.
      {
        if (!star.reverse) {
          leds[star.head] = ColorFromPalette(currentPalette, star.color, 20, currentBlending);  // các bóng trong quá trình rơi sẽ mờ
          if(star.head != startLed)
            leds[star.head-1] = CRGB::Black;     // xóa đi bóng của hoạt ảnh trước
          if (star.tail  == startLed) {         // đã lấp đầy star
            star.head     = startLed;
            star.tail     = startLed+starLength;
            star.freeze   = true;
            star.reverse  = true;
          }
          else {
            star.head++;
            if(star.head == star.tail){
              leds[star.head] = ColorFromPalette(currentPalette, star.color, 250, currentBlending);    // khi chạm tail, nó sẽ phát sáng mạnh
              star.tail--;
              star.head     = startLed;
            }
          }
        }else {
          star.reverse = false;
          for (uint16_t i = startLed; i < startLed+starLength; i++) {
            leds[i] = CRGB::Black;
          }
        }
        break;
      }
    // default:
    //   globalTerminate = true;
    //   Serial.println("active global terminate !");
    //   break;
  }
} 

/*
  bug report : - mode 6 - mode 3   : system error                                                     // done
               - mode 2 - mode 1.2 : (speedBoost) : lỗi các sao băng phía sau / coredump restart esp  // done
               - mode 7 - mode 4   : restart esp                                                      // done
               - mode 4 - mode 1.4 : đèn sáng yếu                                                     // done
               - mode 4 - mode 1.4 + speedBoost : đứng yên      // done
               - mode 2 - mode 1.2 + speedBoost : đứng yên      // done
               - changeColorStrip không hoạt động tại các star  // done
               - speedBoost làm 1 số star không phát sáng       // done
               - freeze(speedBoost) từ controler truyền vào star sẽ làm nhiễu cơ chế đồng bộ hóa kết thúc (mode 1.5 & mode 5)
                  -> fix : chỉ sử dụng delay start , từ chối speedBoost tại 2 mode này .
               - mode 7 : bị switch sang mode 8 ?????? , không hoạt động khi có speedBoost    // done
               - mode 1.3 : cuối chu trình đầu sao băng bị mất.

  Các headPoisition cần được nạp lại sau mỗi chu trình dồng bộ hóa kết thúc.
  - giải thích : sau khi star hoàn thành chu trình, code nội bộ trong star sẽ đặt head về lại vị trí startLED, gây khó xử lý
  => Đề xuất : thay toàn bộ headPoisition = delayStart .
*/
void performance(starState starContainer[], starControler &controler) {
  // delay(500);
  Serial.println("Starting performance...");

  int8_t freeze[numStar];
  uint8_t countFreeze = 0;
  uint8_t oldMode = -1;
  uint16_t countLoop = 0;

  // first setup
  cleanSystem(starContainer, controler);
  setupControler(controler);
  controler.oldMode = oldMode;
  printControler(controler);
  controlerSetupStrip(starContainer, controler);
  oldPalette = currentPalette;
  headBeginEffect(starContainer);
  if(controler.speedBoost) controlerCharge(controler.freeze, freeze);     // speedBoost
  Serial.println("setup new mode done !");
  Serial.print("loop count: ");
  Serial.println(countLoop++);
  unsigned long timeAnchor = millis();
  unsigned long phaseSiftTimeAnchor = millis();

  while (!controler.terminate) {
    if(globalTerminate) {
      globalErrorAndReborn();
      controler.terminate = true;
      Serial.println("system error, shutting down..");
    }
    if ((millis() - timeAnchor) > controler.modeDuration[controler.mode-1] * 1000){      // thay đổi chế độ
      // mode change processing here..
      oldMode = controler.mode;
      cleanSystem(starContainer, controler);
      setupControler(controler);
      controler.oldMode = oldMode;  
      printControler(controler);
      controlerSetupStrip(starContainer, controler);
      oldPalette = currentPalette;
      ChangePalettePeriodically(oldPalette);
      headBeginEffect(starContainer);
      if(controler.speedBoost) controlerCharge(controler.freeze, freeze);     // speedBoost
      Serial.println("setup new mode done !");
      Serial.print("loop count: ");
      Serial.println(countLoop++);
      // 2 ghim thời gian phải được đặt cuối cùng
      timeAnchor = millis();        
      phaseSiftTimeAnchor = millis();
    }

    // Triển khai hoạt ảnh
    if(controler.speedBoost){
      if(countFreeze == 2) {                            // kết thúc 3 vòng chu kỳ
        controlerCharge(controler.freeze, freeze);     // Đặt lại freeze
        countFreeze = 0;
      }else countFreeze++;

      for (uint8_t starIndex = 0; starIndex < numStar; starIndex++) {
        if(controler.phaseSift){                                          // phaseSift
          if(millis() - phaseSiftTimeAnchor < controler.delayStart[starIndex] * 30) continue;
        }
        if(freeze[starIndex] > 1) {
          starContainer[starIndex].freeze = true;
          freeze[starIndex]--;
        }else{
          starContainer[starIndex].freeze = false;
        }
        starAnimation(starIndex, starContainer[starIndex]);
      }          
    }
    else{
      for (uint8_t starIndex = 0; starIndex < numStar; starIndex++) {
        if(controler.phaseSift){                                          // phaseSift
          if(millis() - phaseSiftTimeAnchor < controler.delayStart[starIndex] * 30) continue;
        }
        starAnimation(starIndex, starContainer[starIndex]);
      }    
    }     
    // performance
    FastLED.show();

    // Custom speed cho từng mode khác nhau để chúng đồng bộ qua biến speed từ controler
    // note : việc này sẽ được thực hiện trong hàm setupControler để tăng tốc quá trình tạo hoạt ảnh (done)
    switch (controler.mode) {
      case 3:
      {
        if(isAllStarFreeze(starContainer)){              // tất cả sao băng hoàn thành chu trình
          unFreezeAllStars(starContainer);               // hoàn thành đồng bộ hóa, gỡ băng tất cả
          FastLED.delay(500);
          phaseSiftTimeAnchor = millis();
        }
        break;
      }
      case 5:
      {
        if(isAllStarFreeze(starContainer)){       
          unFreezeAllStars(starContainer);
          FastLED.delay(2000);
          phaseSiftTimeAnchor = millis();
        }
        break;
      }
      case 8:
      {
        if(isAllStarFreeze(starContainer)){
          unFreezeAllStars(starContainer);
          FastLED.delay(1500);
          phaseSiftTimeAnchor = millis();
        }
      }
    }
    FastLED.delay(1000/controler.speed);
  }
}
// --------------------------------------------------
// int8_t mode;                    // trước
// int8_t oldMode;                 // trước
// uint8_t speed;                  // trong :use on mode 1.3(slowdown) and mode 5(speedup)
// uint8_t color;                  // special
// bool changeColorStar;           // ngoài, base on time
// bool changeColorStrip;          // ngoài, base on time
// bool speedBoost                 // trước & ngoài, base on mode and time
// bool phaseSift;                 // trước & ngoài, base on mode and time
// uint8_t headPoisition[numStar]; // trước, base on phaseSift
// uint8_t freeze[numStar];        // trong : use on mode 1.3, mode 2 & mode 5 and speedBoost
// bool terminate;                 // 

// thiết lâp thông số cho controler
void setupControler(starControler &controler) {
  Serial.println("Setup controler..");
  randomMode(controler.oldMode, controler.mode);  // chon mode
  controler.speed   = defaultSpeed;
  controler.bright  = 250;
  /*
    Note : tỉ lệ bù xuất hiện ngẫu nhiên = số mode / số mode không bị từ chối .(với changeColor bonus x 2 do bị loại bỏ trùng)
  */
  controler.changeColorStar  = (random(4) > 0);      // tỉ lệ 3/4
  controler.changeColorStrip = (random(3) > 0);      // tỉ lệ 2/3
  controler.speedBoost       = (random(4) > 0);      // tỉ lệ 3/4
  controler.phaseSift        = (random(2) > 0);      // tỉ lệ 1/2
  controler.changeTail       = (random(6) > 0);      // tỉ lệ 5/6

  if (controler.changeColorStar && controler.changeColorStrip) {  // Loại bỏ ngẫu nhiên 1 biến khi cả 2 cùng true
    if (random(2)) controler.changeColorStrip = false;
    else controler.changeColorStar = false;
  }
  // for test case
  // controler.mode = 8;
  // controler.speedBoost = false;
  // controler.phaseSift = false;

  // mode filter properties and standard speed here :

  if(controler.mode == 1){
    controler.speed *= 1;
  }
  if(controler.mode == 2) {
    controler.speed           = 3;
    controler.changeTail      = false;
  }
  if(controler.mode == 3) {
    controler.speed            = 12;
    controler.changeColorStar  = false;
    controler.speedBoost       = false;
    // controler.changeTail       = false;
  }
  if(controler.mode == 4) {
    controler.speed            = 30;
    controler.changeTail       = false;
    controler.changeColorStar  = true;
  }
  if(controler.mode == 5){                     // mode 2 (đã có cơ chế tự đổi màu)     
    controler.speed            = 100;                          
    controler.changeTail       = false;
    controler.changeColorStar  = false;
    // controler.changeColorStrip = false;
    controler.phaseSift        = false;
    controler.speedBoost       = false;
  }
  if(controler.mode == 6){
    controler.speed            = 2;
    controler.changeTail       = false;
    controler.phaseSift        = false;
    // controler.speedBoost       = false;      // for test case
  }
  if(controler.mode == 7) {
    controler.speed            = 15;
    controler.changeTail       = false;
  }
  if(controler.mode == 8){
    controler.speed           *= 20;
    controler.speedBoost       = false;
    controler.changeTail       = false;
    controler.changeColorStar  = false;
  }
  // -----------------------------------
  // if (controler.phaseSift)  setRandomHeadPoisition(controler);
  
  if (controler.phaseSift)  setRandomDelayStart(controler);
  if (controler.changeTail) setRandomTailLength(controler);
  if (controler.speedBoost) {
    setRandomStarSpeed(controler);
    controler.speed *= 1.5;         // ở chế độ speedBoost, nâng base speed lên 1 chút để tránh những star(slowdown x3) rơi quá chậm.
  }
  //set time per mode :
  for(uint8_t i=0; i < NUM_MODES; i++){
    controler.modeDuration[i] = timeMode;       // default, tùy chỉnh cho mỗi mode 
  }
  // Serial.println("Setup controler done !");
}

// truyền tham số điều khiển từ controler vào các star
void controlerSetupStrip(starState starContainer[], starControler &controler) {
  // Serial.println("Controler setup to Strip ..");
  for (uint8_t i = 0; i < numStar; i++) {
    //setup mode 
    starContainer[i].bright       = controler.bright;
    switch(controler.mode) {
      case 1:
        starContainer[i].mode     = 1;
        starContainer[i].submode  = 1;  
        break;
      case 2:
        starContainer[i].mode     = 1;
        starContainer[i].submode  = 2; 
        break;
      case 3:
        starContainer[i].mode     = 1;
        starContainer[i].submode  = 3; 
        break;
      case 4:
        starContainer[i].mode     = 1;
        starContainer[i].submode  = 4; 
        break;
      case 5:                    
        starContainer[i].mode     = 2;
        break;                                  
      case 6:
        starContainer[i].mode     = 3;
        break;
      case 7:
        starContainer[i].mode     = 4;
        break;
      case 8:
        starContainer[i].mode     = 5;
        starContainer[i].tail     = (i+1) * starLength;
        break;
      default:
        globalTerminate = true;
        break;
    }
    // --------------------------------
    if (controler.phaseSift) {                            // phaseSift
      // starContainer[i].delayStart = controler.headPoisition[i]; 
      // starContainer[i].delayStart = controler.delayStart[i];         // phaseSift + delayStart, handle in animation process, not here
    }
    if (controler.changeColorStar){                       // changeColorStar
      starContainer[i].changeColor = true;
    }else 
      starContainer[i].changeColor = false;
        if (controler.changeColorStrip) {                     // changeColorStrip
      starContainer[i].color = random8();
    }else{
      starContainer[i].color = controler.color;
    }
    if (controler.changeTail){                            // changeTail
      starContainer[i].tail = controler.tail[i];
    }
    // if(controler.speedBoost)                           // speedBoost, handle in animation process, not here
  }
  // Serial.println("Controler setup to strip done.");
}

  /* ( Sử dụng trong hàm setupControler())
   Từ chối changeTail, changeColorStar, changeColorStrip, phaseSift and SpeedBoost tại các mode :
    - mode 1.1 : 
    - mode 1.2 : changeTail
    - mode 1.3 : changeColorStar, (phaseSift, speedBoost)
    - mode 1.4 : changeTail
    - mode 2   : changeTail, changeColorStar,changeColorStrip, phaseSift,
    - mode 3   : changeTail, phaseSift, speedBoost.
    - mode 4   : changeTail
    - mode 5   : changeTail, changeColorStar, (phaseSift, speedBoost)
  NOTE: 
      - luôn chỉ có đồng thời 0 hoặc 1 chế độ changeColor (star/strip) để tránh quá sặc sỡ 
      - Không thể thực hiện phaseSift và speedBoost tại mode 1.3 và mode 5 do speed thay đổi trong chu trình rơi
         -> giải pháp  : mode 1.3 - giảm speed xuống thấp, mode 5 : tăng nhanh speed
                         speedBoost và phaseSift bây giờ khả dụng ở cả 2.
  */

// 2 hàm dưới đây dùng cho đồng bộ kết thúc : cơ chế phụ 4
void unFreezeAllStars(starState starContainer[]) {
  for (uint8_t i = 0; i < numStar; i++) {
    starContainer[i].freeze = false;
  }
}
bool isAllStarFreeze(starState starContainer[]) {
  for (uint8_t i = 0; i < numStar; i++) {
    if (!starContainer[i].freeze) return false;
  }
  return true;
}

//
void setRandomHeadPoisition(starControler &controler) {
  // randomSeed(millis());
  for (uint8_t i = 0; i < numStar; i++) {
    controler.headPoisition[i] = random(1, starLength - 1);
  }
}

void setRandomDelayStart(starControler &controler){
  for(uint8_t i=0; i< numStar; i++){
    controler.delayStart[i] = random(11) * 10;   // 0, 10, 20... 100
  }
}

void setRandomTailLength(starControler &controler){
  uint8_t maxTail = starLength / 2;
  for(uint8_t i=0; i< numStar; i++){
    controler.tail[i] = random(2, maxTail + 1);
  }
}

void setRandomStarSpeed(starControler &controler){
  for(uint8_t i=0; i< numStar; i++){
    controler.freeze[i] = random(1, 4);         // 1, 2, 3
  }
}

void headBeginEffect(starState starContainer[]){
  for(uint8_t i = 0; i< numStar; i++){
    leds[starContainer[i].head] = CRGB::Green;
  }
  FastLED.show();
  FastLED.delay(800);
}

// thiết lập mặc định cho toàn bộ stars
void allStarDefaultSetup(starState starContainer[]) {
  uint8_t starIndex = 0;
  for (uint8_t i = 0; i < numStar; i++) {
    starContainer[i].color        = 1;
    starContainer[i].tail         = defaultTail;
    starContainer[i].bright       = 250;
    starContainer[i].head         = starIndex * starLength;
    starContainer[i].mode         = 1;
    starContainer[i].submode      = 1;
    starContainer[i].changeColor  = false;
    starContainer[i].freeze       = false;
    starIndex++;
  }
  currentPalette = RainbowStripeColors_p;
  currentBlending = LINEARBLEND;
  // turnAllStarBlack();
}

void controlerDefaultSetup(starControler &controler){
  controler.mode             = -1;            
  controler.oldMode          = -1;       
  controler.bright           = 250;
  controler.speed            = defaultSpeed;            
  controler.changeTail       = false;         
  controler.color            = random(1,256);     // chọn ngẫu nhiên màu trong bảng màu hiện     
  controler.changeColorStar  = true;          
  controler.changeColorStrip = false;         
  controler.speedBoost       = false;         
  controler.phaseSift        = false;         
  controler.terminate        = false;  
  
  // note : các thiết lập mảng dưới đây không thực sự cần thiết vì chúng ko được sử dụng
  // khi các biến quyết định bên trên đã được set = false.
  for(uint8_t i=0; i< numStar; i++){
    controler.freeze[i]        = 0;
    controler.headPoisition[i] = i*starLength;
    controler.tail[i]          = defaultTail;           // 5 for real
  }
  for(uint8_t i=0; i< NUM_MODES; i++){
    controler.modeDuration[i]  = timeMode ;        // default
  }
}

void cleanSystem(starState starcontainer[], starControler &controler){
  allStarDefaultSetup(starContainer);
  controlerDefaultSetup(controler);
  globalTerminate = false;
  turnAllStarBlack();
}
void turnAllStarBlack() {
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
  FastLED.show();
  FastLED.delay(50);
}
void randomMode(int8_t &oldMode, int8_t &mode) {
  int8_t temp = mode;
  do {
    mode = random(1, 9);        // mode 1 -> 8
  } while (mode == oldMode);
  oldMode = temp;
  return;
}
void controlerCharge(int8_t a[], int8_t b[]){
  for(uint8_t i=0; i<numStar; i++){
    b[i] = a[i];
  }
}
void globalErrorAndReborn(){
  for(uint8_t i=0; i< numStar; i = i+4){
    leds[i] = CRGB::Red;
  }
  FastLED.show();
  FastLED.delay(1000);
  //ESP.restart();
}

void ChangePalettePeriodically(CRGBPalette16 oldPalette) {
  static uint8_t lastPaletteIndex = 255;
  uint8_t a;
  do {
    a = random(5);
  } while (a == lastPaletteIndex);
  
  lastPaletteIndex = a;
  
  switch (a){
    case 0:
      currentPalette = RainbowStripeColors_p;
      break;
    case 1:
      SetupPurpleAndGreenPalette();
      break;
    case 2:
      currentPalette = CloudColors_p;
      break;
    case 3:
      currentPalette = PartyColors_p;
      break;
    case 4:
      currentPalette = lightningGreen;
      break;
    default:
      currentPalette = oldPalette;
      break;
  }
}
void printControler(starControler controler){
  Serial.print("MODE: ");
  Serial.println(controler.mode);
  // Serial.print("old mode: ");
  // Serial.println(controler.oldMode);
  // Serial.print("speed: ");
  // Serial.println(controler.speed);
  Serial.print("changeTail: ");
  Serial.println(controler.changeTail);
  Serial.print("changeColorStar: ");
  Serial.println(controler.changeColorStar);
  Serial.print("changeColorStrip: ");
  Serial.println(controler.changeColorStrip);
  Serial.print("speedBoost: ");
  Serial.println(controler.speedBoost);
  Serial.print("phaseSift: ");
  Serial.println(controler.phaseSift);
  // Serial.println();
  // Serial.print("HeadPoisition array: ");
  // for(uint16_t i=0; i< numStar; i++){
  //   Serial.print(controler.headPoisition[i]);
  //   Serial.print(" - ");
  // }
  Serial.println();
  Serial.print("speed  :");
  for(uint16_t i=0; i< numStar; i++){
    Serial.print(controler.freeze[i]);
    Serial.print(" - ");
  }
  Serial.println();
  Serial.print("delay start  :");
  for(uint16_t i=0; i< numStar; i++){
    Serial.print(controler.delayStart[i] * 10);
    Serial.print("ms - ");
  }
  // Serial.println();
  // Serial.print("Tail array: ");
  // for(uint16_t i=0; i< numStar; i++){
  //   Serial.print(controler.tail[i]);
  //   Serial.print(" - ");
  // }
  Serial.println();
}
void SetupPurpleAndGreenPalette()
{
    CRGB purple = CHSV( HUE_PURPLE, 255, 255);
    CRGB green  = CHSV( HUE_GREEN, 255, 255);
    CRGB black  = CRGB::Black;
    
    currentPalette = CRGBPalette16(
                                   green,  green,  black,  black,
                                   purple, purple, black,  black,
                                   green,  green,  black,  black,
                                   purple, purple, black,  black );
}

void SetupTotallyRandomPalette()
{
    for( int i = 0; i < 16; ++i) {
        currentPalette[i] = CHSV( random8(), 255, random8());
    }
}

const TProgmemPalette16 myRedWhiteBluePalette_p PROGMEM =
{
CRGB::Red,
CRGB::Gray, // 'white' is too bright compared to red and blue
CRGB::Blue,
CRGB::Black,

CRGB::Red,
CRGB::Gray,
CRGB::Blue,
CRGB::Black,

CRGB::Red,
CRGB::Red,
CRGB::Gray,
CRGB::Gray,
CRGB::Blue,
CRGB::Blue,
CRGB::Black,
CRGB::Black
};

void SetupBlackAndWhiteStripedPalette()
{
    fill_solid( currentPalette, 16, CRGB::Black);
    currentPalette[0] = CRGB::White;
    currentPalette[4] = CRGB::White;
    currentPalette[8] = CRGB::White;
    currentPalette[12] = CRGB::White;
    
}

/*
 - các chế độ trên star :
   1. chế độ sao băng : Mặc định(1), nhỏ giọt (tail=1)(2), phanh gấp(3) (lao nhanh xuống, chậm dần và dừng lại khi head chạm đáy star. Đồng bộ hoàn thành trên tất cả strip.)
                        làm đầy-dọn dẹp(4).
   2. chế độ sáng toàn bộ : nhạt dần <-> sáng dần <-> đổi màu(1), nhấp nháy(2) 
   3. chế độ random : head sẽ đóng vai trò biến nhớ vị trí (để xóa đi khi bật sáng bóng random tiếp theo).
   4. chế độ nảy (13) (nảy lên xuống giữa 2 đầu star).
   5. Lấp đầy : từng hạt rơi xuống. 
   6. thanh dọc : random biến mất rồi xuất hiện / random đứng yên - đổi màu từ trên xuống.
   7. smooth :  thanh đồng loạt đổi màu mượt mà (có thể khó khăn với nhiều led nối tiếp)
*/

/* nếu chỉ sử dụng 1 dải leds, việc setup color và show sẽ đồng bộ trên toàn bộ strip -> các star có tốc độ rơi khác nhau sẽ khó đồng bộ
  Giải pháp :
     1. Sử dụng 4 pin để control 4 dải led có speed rơi khác nhau  -- nhưng MCU chỉ có tối đa 2 core
     2. Tốc độ của các star là bội số của nhau (1,2,3,4). (Khó khăn cho việc code và đồng bộ) - chọn cách này 
     - giải pháp : dùng biến freeze để tạm dừng cập nhật hoạt ảnh

* Tổng kết các cơ chế phụ : 
    1. tốc độ rơi - freeze (mode 1.1, 1.2, 1.3) : sử dụng mảng freeze trong controler để freeze và unfreeze các star
    2. pha ban đầu - headPoisition (mode 1.1, 1.2, 1.3, 1.4, 4, 5) :sd mảng head trong controler để setup vị trí head trong các star trước khi 
                                                                     chuyển đổi sang mode mới
    3. Đồng bộ kết thúc (mode 1.3, 5) :  sử dụng mảng freeze trong controler, chờ các star bị đóng băng toàn bộ trước khi unfreeze tất cả.
    4. Thay đổi tốc độ rơi trong quá trình hoạt ảnh (mode 1.3, 5) : truyền tham trị biến speed từ controler vào bên trong 
    5. delay start : các mode có đồng bộ hóa kết thúc không sử dụng phaseSift (do không đẹp), thay vào đó sử dụng delay start.

  // NOTE: delay start thay thế hoàn toàn được phaseSift, đẹp hơn 

// -------------------------------------------------------------------------
/*
 Giữa mỗi lần chuyển đổi chế độ :
    - đặt lại head
    - setup all black
    - setup all head mới(nếu mode mới yêu cầu lệch pha) lệch pha : sử dụng random head
    - unfreeze all star
    - áp dụng lựa chọn mới : changeColor, color,  

  Smooth - linearBlend sẽ được thực hiện tại hàm cha - quy mô toàn bộ strip, không phải ở từng star (biến currentBlending cục bộ).
  -------------------------
   Ở chế độ rơi nhỏ giọt tích tắc : tail = 0 + low-speed + NOBLEND (LINEARBLEND chỉ giúp chuyển màu mượt mà trên 1 bóng).
*/
