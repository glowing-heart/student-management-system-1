#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <thread>
#include <vector>
#include <mutex>
#include <winsock2.h>
#include <ws2tcpip.h>
#include "json.hpp"

#pragma comment(lib, "ws2_32.lib")
using json = nlohmann::json;
using namespace std;

const int PORT = 8000;
mutex data_mtx;

// 数据模型，对应截图统计项：学生、班级、成绩等
struct Student {
    int id;
    string name;
    string cls;
};
struct ClassInfo {
    int id;
    string className;
};
struct Score {
    int id;
    int stuId;
    string subject;
    double val;
};

vector<Student> students;
vector<ClassInfo> classes;
vector<Score> scores;

// 持久化读写 json
void saveData() {
    lock_guard<mutex> lk(data_mtx);
    json j;
    for (auto& s : students) j["students"].push_back({ {"id",s.id},{""name",s.name},{""cls",s.cls} });
    for (auto& c : classes) j["classes"].push_back({ {"id",c.id},{""name",c.className}});
    for (auto& sc : scores) j["scores"].push_back({{"id",sc.id},{""stuId",sc.stuId},{""sub",sc.subject},{""val",sc.val}});
    ofstream f("data.json");
    f << j.dump(4);
}

void loadData() {
    lock_guard<mutex> lk(data_mtx);
    ifstream f("data.json");
    if (!f.is_open()) return;
    json j = json::parse(f);
    students.clear(); classes.clear(); scores.clear();
    if (j.contains("students")) for (auto& x : j["students"]) students.push_back({x["id"],x["name"],x["cls"]});
    if (j.contains("classes")) for (auto& x : j["classes"]) classes.push_back({x["id"],x["name"]});
    if (j.contains("scores")) for (auto& x : j["scores"]) scores.push_back({x["id"],x["stuId"],x["sub"],x["val"]});
}

    // 简单 HTTP 回复封装
    string makeResponse(const string& body, const string& ctype = "text/html;charset=utf-8") {
        ostringstream oss;
        oss << "HTTP/1.1 200 OK\r\n"
            << "Content-Type: " << ctype << "\r\n"
            << "Content-Length: " << body.size() << "\r\n"
            << "Connection: close\r\n\r\n"
            << body;
        return oss.str();
    }

    // 首页 HTML（对应截图欢迎统计面板简易版）
    string getIndexPage() {
        lock_guard<mutex> lk(data_mtx);
        ostringstream html;
        html << R"(
<!DOCTYPE html>
<html>
<head>
<meta charset=utf-8>
<title>学生信息管理系统</title>
<style>
.box{display:grid;grid-template-columns:repeat(4,1fr);gap:16px;padding:30px}
.card{border:1px solid #ccc;padding:20px;text-align:center;border-radius:12px}
</style>
</head>
<body>
<h2 align=center>欢迎使用学生信息管理系统</h2>
<div class="box">
  <div class="card"><div>在校学生</div><div>)" << students.size() << R"(</div></div>
  <div class="card"><div>班级信息</div><div>)" << classes.size() << R"(</div></div>
  <div class="card"><div>成绩记录</div><div>)" << scores.size() << R"(</div></div>
</div>
<p>接口：/api/stat 返回统计 JSON</p>
</body>
</html>
)";
    return html.str();
}

string getStatJson() {
    lock_guard<mutex> lk(data_mtx);
    json ret;
    ret["studentCount"] = students.size();
    ret["classCount"] = classes.size();
    ret["scoreCount"] = scores.size();
    return ret.dump();
}

void handleClient(SOCKET clientSock) {
    char buf[4096]{};
    int recvLen = recv(clientSock, buf, sizeof(buf) - 1, 0);
    if (recvLen <= 0) { closesocket(clientSock); return; }
    string req(buf);
    string path;
    istringstream iss(req);
    string method, ver;
    iss >> method >> path >> ver;

    string resp;
    if (path == "/" || path == "/login") {
        resp = makeResponse(getIndexPage());
    }
 else if (path == "/api/stat") {
  resp = makeResponse(getStatJson(), "application/json;charset=utf-8");
}
else {
 resp = makeResponse("<h1>404 Not Found</h1>");
}
send(clientSock, resp.c_str(), (int)resp.size(), 0);
closesocket(clientSock);
}

void runServer() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);
    SOCKET serverFd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    u_long opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);
    bind(serverFd, (sockaddr*)&addr, sizeof(addr));
    listen(serverFd, 10);
    cout << "Server running on http://127.0.0.1:" << PORT << endl;
    loadData();

    while (true) {
        SOCKET c = accept(serverFd, nullptr, nullptr);
        thread t(handleClient, c);
        t.detach();
    }
    closesocket(serverFd);
    WSACleanup();
}

int main() {
    runServer();
    return 0;
}
