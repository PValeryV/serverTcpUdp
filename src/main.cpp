#include<iostream>
#include<string>

#include"server.h"

int main() {
    WebServer server("0.0.0.0",1616);
    if(server.start()<0){
        std::cerr<<"server не запустился.\n";
        return -1;
    }


    return 0;
}
