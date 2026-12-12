#include "dll.hpp"
#include <iostream>
using namespace std;

Doublelinklist::Doublelinklist() {
    headptr = new Node();
    tailptr = new Node();

    headptr->llink = nullptr;
    headptr->rlink = tailptr;

    tailptr->llink = headptr;
    tailptr->rlink = nullptr;

    length = 0;
}

Doublelinklist::~Doublelinklist() {
    clear();

    delete headptr;
    delete tailptr;

    headptr = nullptr;
    tailptr = nullptr;
}

void Doublelinklist::Linkafter(Node* targetNode, Node* newNode) {
    if (targetNode == nullptr || newNode == nullptr) {
        return;
    }
    newNode->rlink = targetNode->rlink;
    newNode->llink = targetNode;

    if (targetNode->rlink != nullptr) {
        targetNode->rlink->llink = newNode;
    }

    targetNode->rlink = newNode;

    length++;
}

void Doublelinklist::unlinkNode(Node* node) {
    if (node == nullptr || node == headptr || node == tailptr) {
        return;
    }
    node->rlink->llink = node->llink;
    node->llink->rlink = node->rlink;
    node->llink = nullptr;
    node->rlink = nullptr;

    length--;
}

void Doublelinklist::moveToFront(Node* node) {
    if (node == nullptr || node == headptr || node == tailptr || headptr->rlink == node) {
        return;
    }

    unlinkNode(node);
    Linkafter(headptr, node);
}

void Doublelinklist::removeNode(Node* node) {
    if (node == nullptr || node == headptr || node == tailptr) {
        return;
    }
    unlinkNode(node);
    delete node;
    node = nullptr;
}

void Doublelinklist::clear() {
    Node* current = headptr->rlink;

    while (current != tailptr) {
        Node* nextNode = current->rlink;
        delete current;
        current = nextNode;
    }

    headptr->rlink = tailptr;
    tailptr->llink = headptr;
    length = 0;
}

void Doublelinklist::print() const  { // temp
    Node* current = headptr->rlink;
    while (current != tailptr) {
        cout << current->key << " ";
        current = current->rlink;
    }
    cout << endl;
}

int Doublelinklist::getLength() const {
    return length;
}

bool Doublelinklist::isEmpty() const {
    return headptr->rlink == tailptr;
}

Node* Doublelinklist::insertFront(const string& key, const string& value) {
    Node* newNode = new Node();
    newNode->key = key;
    newNode->value = value;

    Linkafter(headptr, newNode);
    return newNode;
}

Node* Doublelinklist::insertBack(const string& key, const string& value) {
    Node* newNode = new Node();
    newNode->key = key;
    newNode->value = value;

    Linkafter(tailptr->llink, newNode);
    return newNode;
}

string Doublelinklist::popFront() {
    if (headptr->rlink == tailptr) {
        return "";
    }

    string oldKey = headptr->rlink->key;
    removeNode(headptr->rlink);
    return oldKey;
}

string Doublelinklist::popBack() {
    if (tailptr->llink == headptr) {
        return "";
    }

    string oldKey = tailptr->llink->key;
    removeNode(tailptr->llink);
    return oldKey;
}

vector<pair<string, string>> Doublelinklist::getEntries() const {
    vector<pair<string, string>> result;
    result.reserve(static_cast<size_t>(length));

    Node* current = headptr->rlink;
    while (current != tailptr) {
        result.emplace_back(current->key, current->value);
        current = current->rlink;
    }

    return result;
}