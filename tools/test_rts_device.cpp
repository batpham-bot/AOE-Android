#include "rts_device_test.h"
#include <iostream>
int main(){return aoe::rts::deviceTest([](const char* name,bool ok){std::cout<<name<<": "<<(ok?"PASS":"FAIL")<<'\n';})?0:1;}
