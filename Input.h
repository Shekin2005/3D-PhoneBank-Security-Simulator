// Provides small helpers for reading and formatting console input.
#pragma once
#include <iostream>
#include <string>
#include <stdexcept>
#include <iomanip>
#include <sstream>
// Prompts for a line of console input and rejects end-of-input.
inline std::string ask(const std::string& p){std::cout<<p;std::string s;if(!std::getline(std::cin,s))throw std::runtime_error("End of input");return s;}
// Parses a whole signed-integer string and rejects trailing text.
inline long long number(const std::string& s){size_t n;long long v=std::stoll(s,&n);if(n!=s.size())throw std::runtime_error("Enter a whole number");return v;}
// Formats integer cents as a dollar amount.
inline std::string money(long long c){std::ostringstream s;s<<'$'<<c/100<<'.'<<std::setw(2)<<std::setfill('0')<<c%100;return s.str();}
