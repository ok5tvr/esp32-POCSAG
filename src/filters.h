#pragma once
#include <stdint.h>
#include <string.h>

// Bounded Thompson automaton. No recursive backtracking on received messages.
// One workspace per task, reused for successive lines.
class Pattern {
  enum { LIMIT = 192 };
  struct State {
    uint8_t bits[16];
    int a, b;
    bool epsilon;
    void include(unsigned c) { bits[c/8] |= 1u << (c%8); }
    bool has(unsigned c) const { return c < 128 && (bits[c/8] & (1u << (c%8))); }
  } st[LIMIT];
  int used, first, last;
  const char *cur, *end;
  int peek() const { return cur == end ? 0 : (unsigned char)*cur; }
  int node(bool epsilon=true) {
    if (used == LIMIT) return -1;
    st[used] = State{};
    st[used].a = st[used].b = -1;
    st[used].epsilon = epsilon;
    return used++;
  }
  int literal() {
    int c = peek();
    if (!c || c >= 128) return -1;
    ++cur;
    if (c != '\\') return c;
    c = peek();
    if (!c || c >= 128 || (c >= '0' && c <= '9') ||
        (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return -1;
    ++cur;
    return c;
  }
  bool charset(State &s) {
    if (peek() == '.') {
      ++cur;
      memset(s.bits, 255, sizeof s.bits);
    } else if (peek() == '[') {
      ++cur;
      bool negate = peek() == '^';
      if (negate) ++cur;
      if (peek() == ']') return false;
      while (peek() != ']') {
        int lo = literal(), hi = lo;
        if (lo < 0) return false;
        if (peek() == '-' && cur+1 < end && cur[1] != ']') {
          ++cur;
          hi = literal();
          if (hi < lo) return false;
        }
        for (int c=lo;c<=hi;c++) s.include(c);
      }
      ++cur;
      if (negate) for (auto &v:s.bits) v ^= 255;
    } else {
      if (strchr("*+?{}]^$",peek())) return false;
      int c=literal();
      if (c<0) return false;
      s.include(c);
    }
    return true;
  }
  bool expression(int start, int finish, unsigned depth) {
    if (depth > 8) return false;
    for (;;) {
      int tail=node();
      if (tail<0) return false;
      st[start].a=tail;
      bool any=false;
      while (peek() && peek()!=')' && peek()!='|') {
        any=true;
        bool group=peek()=='(';
        int atom=node(group), after=node();
        if (after<0) return false;
        if (group) {
          ++cur;
          if (!expression(atom,after,depth+1) || peek()!=')') return false;
          ++cur;
        } else {
          if (!charset(st[atom])) return false;
          st[atom].a=after;
        }
        st[tail].a=atom;
        int q=peek();
        if (q=='?' || q=='+' || q=='*') {
          ++cur;
          int next=node();
          if (next<0) return false;
          if (q!='+') st[tail].b=next;
          if (q!='?') st[after].b=atom;
          st[after].a=next;
          after=next;
        }
        tail=after;
      }
      if (!any) return false;
      st[tail].a=finish;
      if (peek()!='|') return true;
      ++cur;
      int next=node();
      if (next<0) return false;
      st[start].b=next;
      start=next;
    }
  }
  struct Set {bool seen[LIMIT]; uint8_t ids[LIMIT]; int n;};
  void add(Set &s,int i) {
    if (i>=0 && !s.seen[i]) {s.seen[i]=true;s.ids[s.n++]=i;}
  }
  void expand(Set &s) {
    for (int k=0;k<s.n;k++) {
      const auto &v=st[s.ids[k]];
      if (v.epsilon) {add(s,v.a);add(s,v.b);}
    }
  }
public:
  bool compile(const char *p,const char *stop) {
    cur=p;end=stop;used=0;
    if (peek()=='^') ++cur;
    if (end>cur && end[-1]=='$') {
      const char *t=end-1;
      while (t>cur && t[-1]=='\\') --t;
      if ((end-1-t)%2==0) --end;
    }
    first=node();last=node();
    return expression(first,last,0) && cur==end;
  }
  bool match(const char *msg) {
    Set sets[2]{};
    Set *a=sets,*b=sets+1;
    add(*a,first);expand(*a);
    for (;*msg;msg++) {
      memset(b,0,sizeof *b);
      for (int k=0;k<a->n;k++) {
        const auto &v=st[a->ids[k]];
        if (!v.epsilon && v.has((unsigned char)*msg)) add(*b,v.a);
      }
      if (!b->n) return false;
      expand(*b);
      Set *tmp=a;a=b;b=tmp;
    }
    return a->seen[last];
  }
};

struct TxFilters {
  char rics[513], block[513], allow[513];
  // null means permitted. A null message validates every rule without matching.
  const char *check(Pattern &re,unsigned ric,const char *msg) const {
    const char *p=rics;
    while (*p==' ') ++p;
    while (*p) {
      unsigned value=0;
      if (*p<'0'||*p>'9') return "INVALID RIC";
      do {
        value=value*10+(*p++-'0');
        if (value>2097151) return "INVALID RIC";
      } while (*p>='0'&&*p<='9');
      if (msg && ric==value) return "RIC";
      while (*p==' ') ++p;
      if (!*p) break;
      if (*p++!=',') return "INVALID RIC";
      while (*p==' ') ++p;
      if (!*p) return "INVALID RIC";
    }
    for (int mode=0;mode<2;mode++) {
      p=mode?allow:block;
      while (*p) {
        const char *stop=p+strcspn(p,"\r\n");
        if (stop!=p && *p!='#') {
          if (!re.compile(p,stop)) return mode?"INVALID ALLOW":"INVALID BLOCK";
          if (msg && re.match(msg)!=bool(mode)) return mode?"ALLOW":"BLOCK";
        }
        p=*stop?stop+1:stop;
      }
    }
    return nullptr;
  }
};
