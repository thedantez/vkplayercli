#ifndef AUTH_HPP
#define AUTH_HPP

#include <string>

std::string get_player_config_path();
std::string load_token();
bool save_token(const std::string& token);
std::string parse_token_from_url(const std::string& input);
bool authorize_vk(std::string& token_out);

#endif
