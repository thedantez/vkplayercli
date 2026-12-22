#include "network.hpp"
#include <iostream>
#include <nlohmann/json.hpp>

//callback for curl: wrote data
size_t write_to_string(void* contents, size_t size, size_t nmemb, void* userp) {
	static_cast<std::string*>(userp)->append(static_cast<char*>(contents), size * nmemb);
	return size * nmemb;
}

std::string send_request(const std::string& method, const std::string& params, const std::string& token, int offset) {
	CURL* curl = curl_easy_init();
	std::string read_buffer;

	if (!curl) {
		std::cerr << "curl_easy_init failed\n";
		return read_buffer;
	}

	char* escaped_token = curl_easy_escape(curl, token.c_str(), static_cast<int>(token.size()));
	std::string encoded_token = escaped_token ? escaped_token : token;
	if (escaped_token) curl_free(escaped_token);

	std::string url = "https://api.vk.ru/method/" + method + "?";
	if (!params.empty()) {
		url += params + "&";
	}
	if (offset >= 0) {
		url += "offset=" + std::to_string(offset) + "&";
	}
	url += "access_token=" + encoded_token + "&v=5.236";

	curl_easy_setopt(curl, CURLOPT_USERAGENT, "KateMobileAndroid/56 lite (Android 4.4.2; SDK 19; x86; google Nexus 5; en)");
	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_to_string);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &read_buffer);
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);

	CURLcode res = curl_easy_perform(curl);
	if (res != CURLE_OK) {
		std::cerr << "Network error (" << method << "): " << curl_easy_strerror(res) << '\n';
	}
	curl_easy_cleanup(curl);
	return read_buffer;
}

int extract_vk_error_code(const std::string& json_raw) {
	if (json_raw.empty()) return 0;
	try {
		auto j = nlohmann::json::parse(json_raw);
		if (j.is_object() && j.contains("error") && j["error"].is_object()) {
			auto& err = j["error"];
			if (err.contains("error_code") && err["error_code"].is_number_integer()) {
				return err["error_code"].get<int>();
			}
		}
	} catch (const nlohmann::json::exception&) {
	}
	return 0;
}

std::string extract_vk_error_msg(const std::string& json_raw) {
	if (json_raw.empty()) return "";
	try {
		auto j = nlohmann::json::parse(json_raw);
		if (j.is_object() && j.contains("error") && j["error"].is_object()) {
			auto& err = j["error"];
			if (err.contains("error_msg") && err["error_msg"].is_string()) {
				return err["error_msg"].get<std::string>();
			}
		}
	} catch (const nlohmann::json::exception&) {
	}
	return "";
}

std::string get_current_user_id(const std::string& token) {
	std::string json = send_request("users.get", "", token);
	if (json.empty()) return "";

	try {
		auto j = nlohmann::json::parse(json);
		if (j.is_object() && j.contains("response") && j["response"].is_array() && !j["response"].empty()) {
			const auto& user = j["response"][0];
			if (user.is_object() && user.contains("id") && user["id"].is_number_integer()) {
				return std::to_string(user["id"].get<int64_t>());
			}
		}
	} catch (const nlohmann::json::exception& e) {
		std::cerr << "JSON error (users.get): " << e.what() << '\n';
	}
	return "";
}

int total_count_all_tracks(const std::string& token, const std::string& owner_id) {
	std::string params = "count=0&https=1";
	if (!owner_id.empty()) {
		params += "&owner_id=" + owner_id;
	}
	std::string json = send_request("audio.get", params, token);
	if (json.empty()) return 0;

	try {
		auto j = nlohmann::json::parse(json);
		if (j.is_object() && j.contains("error") && j["error"].is_object()) {
			int code = j["error"].value("error_code", 0);
			std::string msg = j["error"].contains("error_msg") && j["error"]["error_msg"].is_string()
				? j["error"]["error_msg"].get<std::string>()
				: "Unknown error";
			std::cerr << "VK API error " << code << ": " << msg << '\n';
			return 0;
		}
		if (j.is_object() && j.contains("response") && j["response"].is_object()) {
			const auto& resp = j["response"];
			if (resp.contains("count") && resp["count"].is_number_integer()) {
				return resp["count"].get<int>();
			}
		}
	} catch (const nlohmann::json::exception& e) {
		std::cerr << "JSON error: " << e.what() << '\n';
	}
	return 0;
}
