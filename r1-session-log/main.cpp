#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>

using namespace std;


class MyStack {
private:
    string* data;
    int capacity;
    int top_index;

public:
    MyStack() {
        capacity = 16;
        top_index = -1;
        data = new string[capacity];
    }

    MyStack(const MyStack& other) { //конструктор копирования для транзакции
        capacity = other.capacity;
        top_index = other.top_index;
        data = new string[capacity];
        for (int i = 0; i <= top_index; ++i) data[i] = other.data[i];
    }

    MyStack& operator=(const MyStack& other) {
        if (this != &other) {
            delete[] data;
            capacity = other.capacity;
            top_index = other.top_index;
            data = new string[capacity];
            for (int i = 0; i <= top_index; ++i) data[i] = other.data[i];
        }
        return *this;
    }

    ~MyStack() { //деструктор
        delete[] data;
    }

    void push(const string& val) {
        if (top_index + 1 >= capacity) { //есть ли место
            capacity *= 2; // нету *= 2
            string* new_data = new string[capacity]; //новый масив
            for (int i = 0; i <= top_index; ++i) new_data[i] = data[i]; //копирование
            delete[] data; //- старый
            data = new_data; //присваивания старого адреса
        }
        data[++top_index] = val;
    }

    void pop() {
        if (top_index >= 0) top_index--; //индекс ниже
    }

    string top() const { //верхний
        return data[top_index];
    }

    bool empty() const { //пуст ли
        return top_index == -1;
    }

    int size() const { //текущее кол элементов
        return top_index + 1;
    }
};

struct Session {
    int line_num;
    string name;
};

int main(int argc, char* argv[]) {
    if (argc < 3) return 1; // проверка количество входных файлов, аргументов in out

    ifstream input(argv[1]); // открыл для чтения
    ofstream output(argv[2]); // открыл для записи

    if (!input.is_open() || !output.is_open()) return 1; //открыл ли

    
    unordered_map<string, MyStack> user_stacks; // хранилище стеков
    
    vector<Session> open_sessions; //сесии 
    int sessions_count = 0;        
    
    
    vector<string> scan_errors; //ошибки по ходу чтения
    vector<string> eof_errors; //конечные ошибки

    string line; 
    int line_number = 0;

    
    int current_active = 0; //текущая активность пользователей
    int max_active = 0; // максимальная активность пользователей
    int peak_line = 0; //номер строки пика

    
    bool in_transaction = false; //активность транзакции
    int begin_line_num = 0; // номер строки начала транзакции
    unordered_map<string, MyStack> tx_snapshot_stacks; //копия user_stack на момент BEGIN
    vector<Session> tx_snapshot_sessions; //копия списка открытых сессий
    int tx_snapshot_active = 0; //копия счетчика активности

    while (getline(input, line)) { //читаем построчно файлик
        line_number++;

        istringstream iss(line); // строка в поток, которую можно вытаскивать слова через пробел
        string command, name; // login, logout name
        
        if (!(iss >> command)) continue; // можно ли вытащить вытащить первое слово в command

        
        if (command == "BEGIN") { //если транзакция уже открыта - пищем ошибку, если нет то открываем
            if (in_transaction) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " nested_begin");
            } else {
                in_transaction = true;
                begin_line_num = line_number;
                
                tx_snapshot_stacks = user_stacks;
                tx_snapshot_sessions = open_sessions;
                tx_snapshot_active = current_active;
            }
            continue;
        }
        else if (command == "COMMIT") { // если не открыта ошибка
            if (!in_transaction) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " no_transaction");
            } else {
                in_transaction = false;
            }
            continue;
        }
        else if (command == "ROLLBACK") { // если не открыта ошибка иначе возвращаем все из снимка и стираем все что внутри
            if (!in_transaction) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " no_transaction");
            } else {
                in_transaction = false;
                
                user_stacks = tx_snapshot_stacks;
                open_sessions = tx_snapshot_sessions;
                current_active = tx_snapshot_active;
            }
            continue;
        }

        
        if (command == "LOGIN") { //строки login
            if (!(iss >> name)) { // ничего лишнего в имени толькобуквы цифры
                scan_errors.push_back("ERROR " + to_string(line_number) + " bad_event");
                continue;
            }
            
            string extra;
            if (iss >> extra) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " bad_event");
                continue;
            }

            bool valid_name = true;
            for (char c : name) {
                if (!isalnum(c)) { valid_name = false; break; }
            }
            if (!valid_name) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " bad_event");
                continue;
            }

            user_stacks[name].push(name); // все ок - кладет имя в стек в словаре.
            open_sessions.push_back({line_number, name}); //запоминает в общий список
            
            current_active++; // +1 в сети
            if (current_active > max_active) { //обновление пика людей
                max_active = current_active;
                peak_line = line_number;
            }

        } else if (command == "LOGOUT") {
            if (!(iss >> name)) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " bad_event");
                continue;
            }
            
            string extra;
            if (iss >> extra) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " bad_event");
                continue;
            }

            bool valid_name = true;
            for (char c : name) {
                if (!isalnum(c)) { valid_name = false; break; }
            }
            if (!valid_name) {
                scan_errors.push_back("ERROR " + to_string(line_number) + " bad_event");
                continue;
            }

            if (user_stacks.find(name) == user_stacks.end() || user_stacks[name].empty()) { //проверка на логин до логаута
                scan_errors.push_back("ERROR " + to_string(line_number) + " logout_without_login");
            } else {
                user_stacks[name].pop(); //убираем из стека
                sessions_count++;  // счетчик сессий+
                
                for (int i = open_sessions.size() - 1; i >= 0; --i) { //удаление из списка с конца
                    if (open_sessions[i].name == name) {
                        open_sessions.erase(open_sessions.begin() + i);
                        break;
                    }
                }
                current_active--;
            }
        } else { //иначе команда которую мы не знаем не логин.
            scan_errors.push_back("ERROR " + to_string(line_number) + " bad_event");
        }
    }

    
    if (in_transaction) { //если транзакция открыта а комита или роллбека небыло то ошимка
        
        eof_errors.push_back("ERROR " + to_string(begin_line_num) + " transaction_not_closed");
    }

    
    sort(open_sessions.begin(), open_sessions.end(), [](const Session& a, const Session& b) { //сортируем открытые сессии по номеру строки а потом циклом проходимся и пишем нот клозет для каждого
        return a.line_num < b.line_num;
    });//сортируем открытые сессии по номеру строки а потом циклом проходимся и пишем нот клозет для каждого
    for (const auto& s : open_sessions) {
        eof_errors.push_back("ERROR " + to_string(s.line_num) + " session_not_closed");
    }

    
    for (const string& err : scan_errors) {
        output << err << "\n";
    }
    
    for (const string& err : eof_errors) {
        output << err << "\n";
    }
    
    output << "SESSIONS " << sessions_count << "\n";

    
    cerr << "# stats: peak_concurrent=" << max_active << " at line=" << peak_line << "\n";
// вывод статистики в cerr пиковую кол людей и строка на которой был пик
    return 0;
}