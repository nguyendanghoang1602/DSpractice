#pragma once
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstring>
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using socket_t = SOCKET;
constexpr socket_t bad_socket = INVALID_SOCKET;
inline void close_socket(socket_t s) { closesocket(s); }
struct NetworkInit { NetworkInit(){WSADATA w; if (WSAStartup(MAKEWORD(2,2), &w)) throw std::runtime_error("WSAStartup failed");} ~NetworkInit(){WSACleanup();} };
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
constexpr socket_t bad_socket = -1;
inline void close_socket(socket_t s) { close(s); }
struct NetworkInit {};
#endif

namespace rpc {
constexpr uint32_t MAGIC = 0x52504332; // RPC2
constexpr uint32_t MAX_PAYLOAD = 1024 * 1024;
constexpr uint32_t CHUNK_SIZE = 64 * 1024;
enum Method : uint32_t { BEGIN_UPLOAD = 1, WRITE_CHUNK = 2, FINISH_UPLOAD = 3 };
struct Message { uint32_t id, method, status; std::vector<uint8_t> body; };
inline void append_u32(std::vector<uint8_t>& out, uint32_t n) { for (int i=3;i>=0;--i) out.push_back(static_cast<uint8_t>(n >> (i*8))); }
inline void append_u64(std::vector<uint8_t>& out, uint64_t n) { for (int i=7;i>=0;--i) out.push_back(static_cast<uint8_t>(n >> (i*8))); }
inline uint32_t take_u32(const std::vector<uint8_t>& in, size_t& p) { if(in.size()-p<4) throw std::runtime_error("Truncated uint32"); uint32_t n=0; for(int i=0;i<4;i++) n=(n<<8)|in[p++]; return n; }
inline uint64_t take_u64(const std::vector<uint8_t>& in, size_t& p) { if(in.size()-p<8) throw std::runtime_error("Truncated uint64"); uint64_t n=0; for(int i=0;i<8;i++) n=(n<<8)|in[p++]; return n; }
inline void append_string(std::vector<uint8_t>& out, const std::string& str) { append_u32(out, static_cast<uint32_t>(str.size())); out.insert(out.end(), str.begin(), str.end()); }
inline std::string take_string(const std::vector<uint8_t>& in, size_t& p) { uint32_t len=take_u32(in,p); if(len>in.size()-p) throw std::runtime_error("Truncated string"); std::string s(in.begin()+p,in.begin()+p+len); p+=len; return s; }
inline void write_all(socket_t s, const uint8_t* data, size_t size) { while(size){ int n=send(s,reinterpret_cast<const char*>(data),static_cast<int>(size>65536?65536:size),0); if(n<=0) throw std::runtime_error("Socket send failed"); data+=n;size-=n; } }
inline bool read_all(socket_t s, uint8_t* data, size_t size, bool can_eof=false) { bool first=true; while(size){int n=recv(s,reinterpret_cast<char*>(data),static_cast<int>(size>65536?65536:size),0); if(n==0 && can_eof && first) return false; if(n<=0) throw std::runtime_error("Socket receive failed"); first=false; data+=n;size-=n;} return true; }
inline void send_message(socket_t s, const Message& m){std::vector<uint8_t> frame;frame.reserve(20+m.body.size());append_u32(frame,MAGIC);append_u32(frame,m.id);append_u32(frame,m.method);append_u32(frame,m.status);append_u32(frame,static_cast<uint32_t>(m.body.size())); frame.insert(frame.end(),m.body.begin(),m.body.end());write_all(s,frame.data(),frame.size());}
inline bool receive_message(socket_t s, Message& m){uint8_t hdr[20];if(!read_all(s,hdr,sizeof hdr,true))return false;std::vector<uint8_t> h(hdr,hdr+20);size_t p=0;if(take_u32(h,p)!=MAGIC)throw std::runtime_error("Invalid RPC magic");m.id=take_u32(h,p);m.method=take_u32(h,p);m.status=take_u32(h,p);uint32_t len=take_u32(h,p);if(len>MAX_PAYLOAD)throw std::runtime_error("RPC body too large");m.body.resize(len);if(len)read_all(s,m.body.data(),len);return true;}
constexpr uint64_t FNV_OFFSET=14695981039346656037ULL;
inline uint64_t update_hash(uint64_t hash, const uint8_t* data, size_t n){for(size_t i=0;i<n;i++){hash ^= data[i];hash *= 1099511628211ULL;}return hash;}
inline bool valid_name(const std::string& n){if(n.empty()||n.size()>120||n=="."||n=="..")return false;for(unsigned char c:n)if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;return true;}
inline socket_t connect_tcp(const std::string& host, const std::string& port){struct addrinfo hints{};hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;struct addrinfo* result=nullptr;if(getaddrinfo(host.c_str(),port.c_str(),&hints,&result)!=0)throw std::runtime_error("Cannot resolve host");socket_t s=bad_socket;for(auto* p=result;p;p=p->ai_next){s=socket(p->ai_family,p->ai_socktype,p->ai_protocol);if(s==bad_socket)continue;if(connect(s,p->ai_addr,static_cast<int>(p->ai_addrlen))==0)break;close_socket(s);s=bad_socket;}freeaddrinfo(result);if(s==bad_socket)throw std::runtime_error("Cannot connect to server");return s;}
inline socket_t listen_tcp(const std::string& port){socket_t s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(s==bad_socket)throw std::runtime_error("Cannot create socket");int reuse=1;setsockopt(s,SOL_SOCKET,SO_REUSEADDR,reinterpret_cast<const char*>(&reuse),sizeof reuse);sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=htons(static_cast<uint16_t>(std::stoi(port)));if(bind(s,reinterpret_cast<sockaddr*>(&addr),sizeof addr)!=0||listen(s,4)!=0){close_socket(s);throw std::runtime_error("Cannot bind/listen (port in use?)");}return s;}
} // namespace rpc
