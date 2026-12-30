#include "platform/XeenAndroid.h"
#include "app/XeenPlayerSupport.h"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cerrno>
#include <jni.h>
#include <stdexcept>
#include <unistd.h>
namespace mmodern {
namespace {
// One call into GameActivity, from any thread. SDL attaches the thread.
class Activity {
public:
 Activity():env(static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv())) {
  if(!env || env->PushLocalFrame(16)!=0)throw std::runtime_error("The phone's file access is unavailable.");
  object=static_cast<jobject>(SDL_AndroidGetActivity());
  if(!object){env->PopLocalFrame(nullptr);throw std::runtime_error("The phone's file access is unavailable.");}
  type=env->GetObjectClass(object);
 }
 ~Activity(){env->PopLocalFrame(nullptr);}
 Activity(const Activity &)=delete;
 Activity &operator=(const Activity &)=delete;
 jmethodID method(const char *name,const char *signature) {
  const auto id=env->GetMethodID(type,name,signature);check();return id;
 }
 jstring text(const std::string &value){const auto result=env->NewStringUTF(value.c_str());check();return result;}
 std::string text(jobject value) {
  if(!value)return {};
  const auto source=static_cast<jstring>(value);
  const char *bytes=env->GetStringUTFChars(source,nullptr);
  if(!bytes){check();return {};}
  std::string result=bytes;env->ReleaseStringUTFChars(source,bytes);return result;
 }
 void check() {
  if(!env->ExceptionCheck())return;
  env->ExceptionDescribe();env->ExceptionClear();
  throw std::runtime_error("The phone could not read the folder.");
 }
 JNIEnv *env;jobject object=nullptr;jclass type=nullptr;
};
class Folder final:public XeenImportSource {
public:
 explicit Folder(std::string tree):_tree(std::move(tree)){}
 std::vector<Entry> list(const std::string &id) override {
  Activity activity;
  // Four strings an entry: name, document, size, and "1" for a folder.
  const auto rows=static_cast<jobjectArray>(activity.env->CallObjectMethod(activity.object,
   activity.method("listFolder","(Ljava/lang/String;Ljava/lang/String;)[Ljava/lang/String;"),activity.text(_tree),activity.text(id)));
  activity.check();
  if(!rows)throw std::runtime_error("The phone could not read the folder.");
  std::vector<Entry> result;
  const auto field=[&](jsize index) {
   const auto value=activity.env->GetObjectArrayElement(rows,index);activity.check();
   auto text=activity.text(value);activity.env->DeleteLocalRef(value);return text;
  };
  for(jsize i=0,count=activity.env->GetArrayLength(rows);i+3<count;i+=4)
   result.push_back({field(i),field(i+1),std::stoll(field(i+2)),field(i+3)=="1"});
  return result;
 }
 Reader open(const Entry &file) override {
  Activity activity;
  const int fd=activity.env->CallIntMethod(activity.object,
   activity.method("openDocument","(Ljava/lang/String;Ljava/lang/String;)I"),activity.text(_tree),activity.text(file.id));
  activity.check();
  if(fd<0)throw std::runtime_error("The phone could not open "+file.name+".");
  const auto owned=std::shared_ptr<int>(new int(fd),[](int *value){::close(*value);delete value;});
  return [owned,name=file.name](char *data,std::size_t size) {
   ssize_t count;do {count=::read(*owned,data,size);}while(count<0 && errno==EINTR);
   if(count<0)throw std::runtime_error("The phone could not read "+name+".");
   return std::size_t(count);
  };
 }
private:
 std::string _tree;
};
}
XeenSetupScreen::Host xeenAndroidSetup() {
 XeenSetupScreen::Host host;
 host.base=std::filesystem::u8path(SDL_AndroidGetInternalStoragePath());
 host.choose=[] {
  Activity activity;
  activity.env->CallVoidMethod(activity.object,activity.method("chooseFolder","()V"));activity.check();
 };
 host.chosen=[]()->std::optional<std::string> {
  Activity activity;
  const auto value=activity.env->CallObjectMethod(activity.object,activity.method("takeChosenFolder","()Ljava/lang/String;"));
  activity.check();
  return value?std::optional<std::string>(activity.text(value)):std::nullopt;
 };
 host.open=[](const std::string &tree){return std::make_unique<Folder>(tree);};
 host.check=xeenCheckGameFolder;
 return host;
}
}
