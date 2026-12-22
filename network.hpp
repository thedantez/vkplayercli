#ifndef NETWORK_HPP
#define NETWORK_HPP

#include <string>
#include <curl/curl.h>

std::string send_request(const std::string& method, const std::string& params, const std::string& token, int offset = -1);
int total_count_all_tracks(const std::string& token, const std::string& owner_id = "");
std::string get_current_user_id(const std::string& token);
int extract_vk_error_code(const std::string& json_raw);
std::string extract_vk_error_msg(const std::string& json_raw);

#endif