"""Execute the vendored enum_process dispatcher against a fake USB backend.

Regression: rejecting one dock function must run cancellation before advancing,
then permit enumeration of the next device. No USB hardware/SDK needed.
"""
from pathlib import Path
import re,subprocess,tempfile,sys
source=(Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'ThirdParty/esp-idf-usb-filter/enum.c').read_text()
stages=re.search(r'typedef enum \{.*?\} enum_stage_t;',source,re.S).group()
start=source.index('esp_err_t enum_process(void)\n{')
level=0
for end in range(source.index('{',start),len(source)):
    level += (source[end]=='{')-(source[end]=='}')
    if level==0:break
process=source[start:end+1]
harness=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_STATE -2
#define ENUM_CHECK(c,e) do {if(!(c))return e;}while(0)
#define USB_PROC_REQ_SOURCE_ENUM 1
#define SET_ADDR_RECOVERY_INTERVAL_MS 10
#define pdMS_TO_TICKS(x) (x)
#define vTaskDelay(x) ((void)(x))
STAGES
static unsigned cleanups, advances, scheduled;
static bool reject;
static void schedule(int source,bool isr,void* arg){assert(source==1&&!isr&&!arg);scheduled++;}
static struct {
 struct {enum_stage_t stage;} single_thread;
 struct {void (*proc_req_cb)(int,bool,void*);void* proc_req_cb_arg;} constant;
} driver,*p_enum_driver=&driver;
static esp_err_t select_active_configuration(void){
 if(reject)driver.single_thread.stage=ENUM_STAGE_CANCEL;
 return ESP_OK;
}
static esp_err_t stage_cancel(void){cleanups++;return ESP_OK;}
static esp_err_t stage_complete(void){return ESP_OK;}
static esp_err_t second_reset_request(void){return ESP_OK;}
static esp_err_t control_request(enum_stage_t s){return ESP_OK;}
static esp_err_t control_response_handling(enum_stage_t s){return ESP_OK;}
static bool set_next_stage(bool ok){assert(ok);advances++;driver.single_thread.stage=ENUM_STAGE_IDLE;return false;}
PROCESS
int main(void){
 driver.constant.proc_req_cb=schedule;
 // A rejected Ethernet device must schedule CANCEL, not silently enter IDLE.
 driver.single_thread.stage=ENUM_STAGE_SELECT_CONFIG;reject=true;
 assert(enum_process()==ESP_OK);
 assert(driver.single_thread.stage==ENUM_STAGE_CANCEL);
 assert(scheduled==1&&cleanups==0&&advances==0);
 // The next dispatcher pass must notify the hub and release its port.
 assert(enum_process()==ESP_OK);
 assert(cleanups==1&&advances==1&&driver.single_thread.stage==ENUM_STAGE_IDLE);
 // A subsequent MIDI device must take the normal, non-cancellation path.
 driver.single_thread.stage=ENUM_STAGE_SELECT_CONFIG;reject=false;
 assert(enum_process()==ESP_OK);
 assert(cleanups==1&&advances==2&&scheduled==1);
}
'''.replace('STAGES',stages).replace('PROCESS',process)
with tempfile.TemporaryDirectory() as tmp:
    c=Path(tmp)/'test.c';binary=Path(tmp)/'test';c.write_text(harness)
    subprocess.run(['clang','-std=c11','-fsanitize=address,undefined',str(c),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print('PASS: actual enum dispatcher cancels rejected devices before advancing; subsequent MIDI enumeration proceeds')
