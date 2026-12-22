#include <iostream>
#include <signal.h>
#include "server.h"
const char* nirvana_ascii=R"(                                                                                                   
                                                                      
                                                                      
                          oaaaaaaaaaaaaaaaa                           
                   #aaaaaaaaaaaaaaaaaaaaaaaaaaaa                      
                aaaaaaaaaa                 aaaaaaao                   
             aaaaaaa                           aaaaaa                 
           *aaaaa                                 aaaaa               
          aaaa#                                     aaaaa             
        Xaaaa                          #    ao        aaaaa           
        aaaa                          aaa# aaa          aaaa          
       aaaa      a#   aaa               aaaaa            oaaah        
       aaa       aa baao                 aaaa#             aaaa       
      aaaa        aaaa                  aaa aaaa            aaaa      
      aaaa        aaaa                  aa                   aaa      
      aaam       aaa aaa                a                    oaaa     
     oaaa        aa   aa                                      aaaa    
     aaak                                           aaaaao    #aaa    
    #aaa                                              aaaaa    aaa    
    aaao                                              aa       aaaa   
    aaa                                              aaa       aaaa   
   #aaa    aaaaa                                     aa#       aaaa   
   aaaa  aaaaa                                       aa        aaaa   
   aaaa #a  aao                                     aao        aaa    
   aaaa      aa                                    aaa#        aaa    
   oaaa      aaa                                  #aaaaaa     aaaa    
    aaa       aaaa#                              #aaaa paao   aaa     
    aaao        aaaaaaaaa                       oaaoaaaa aa  aaaa     
    aaaa               aaaa                    aaaaaaao  aa aaaa      
     aaaa                aaa                 aaa#   aaaaaaaaaaa       
     #aaao                haaa#       oaaaaaaaa       aaa aaaa        
      aaaaa                 #aaaaaaaaaaak                aaaa         
        aaaa#                    #b##                  aaaaa          
         *aaaaa                                     oaaaaa            
           ]aaaaaao                              aaaaaaa              
               aaaaaaaaah                   oaaaaaaaa                 
                   aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa                    
                        #aaaaaaaaaaaaaaaaaaa#                         
                                                                      
                                                                      
                                                                                           
)";
int main (){
    signal(SIGPIPE,SIG_IGN);
    TcpServer server(28333);
    std::cout << nirvana_ascii << std::endl;
    if (!server.start()){
        return 1;
    }
    server.run();
    return 0;
}
