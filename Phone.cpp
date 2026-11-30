// Implements the console phone interface.
#include "Phone.h"
#include "Input.h"
#include <ctime>
using namespace std;
// Runs the phone lock menu and opens the bank or training application.
void Phone::run(){while(true){time_t t=time(nullptr);cout<<"\n=== PHONE LOCK SCREEN ===\n"<<put_time(localtime(&t),"%A, %B %d %Y %I:%M %p")<<'\n';auto c=ask("Press ENTER to unlock; type lab for training or exit: ");if(c=="exit")return;if(c=="lab"){lab.run();continue;}if(!c.empty())continue;if(ask("Enter PIN: ")!="1234"){cout<<"Incorrect PIN.\n";continue;}while(true){c=ask("\n=== SMARTPHONE ===\nPress ENTER to open Bank App\n1 Bank App\n2 Lock phone\n3 Exit\nSelect: ");if(c=="3")return;if(c=="2")break;if(c.empty()||c=="1")bank.run();}}}
