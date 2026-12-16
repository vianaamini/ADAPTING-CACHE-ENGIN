#pragma once
#include <string>
#include <vector>
using namespace std;

struct Node 
{
    string value;
    string key;
    Node* llink = nullptr;
    Node* rlink = nullptr;
};


class Doublelinklist
{
    public :
        Doublelinklist();
        ~Doublelinklist();
        Doublelinklist(const Doublelinklist&) = delete;
        Doublelinklist& operator=(const Doublelinklist&) = delete;
        Node* insertFront(const string& key, const string& value);
        Node* insertBack(const string& key, const string& value);
        void moveToFront(Node* node);
        void removeNode(Node* node);
        string popFront();
        string popBack();
        //void print() const;//temp
        bool isEmpty() const;
        int getLength() const;
        void clear();
    vector<pair<string, string>> getEntries() const;
       
    private :
        Node* headptr;
        Node* tailptr;
        int length = 0;
        void Linkafter(Node* targetNode, Node* newNode);
        void unlinkNode(Node* node);
};