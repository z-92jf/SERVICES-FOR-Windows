/*
 * SERVICES FOR Windows
 * Copyright (C) 2026-2027 Additive Studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

/*author: z_92jf*/
/*
模块: five_stones_go - 五子棋
职责: 内置五子棋游戏(原"外部程序-五子棋")
说明: 本模块内部使用的常量/结构体均定义在本文件, 对外只暴露 five_stones_go()
 */
#include "five_stones_go.h"
#include "common.h"

//外部程序-五子棋↓以下内容；五子棋的相关自定义函数后缀_fsg
constexpr int Nfsg=25;
long long fx[4][2]={{1,1},{1,0},{0,1},{1,-1}};
string C[20]={"●","○","﹢","═","║","╔","╚","╗","╝","?"};//╋
void color_fsg(long long a){//颜色函数
	SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE),a);
}
void gotoxy_fsg(long long x,long long y){
	COORD pos;
	pos.X=2*x;
	pos.Y=y;
	SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE),pos);
}
struct Gomoku{
	long long m[50][50],nx,ny;
	void reset_fsg()
	{
		clearScreen();
		memset(m,-1,sizeof(m));
		color_fsg(7);
		for (long long i=1; i<=Nfsg; i++){
			gotoxy_fsg(0,i);cout<<C[4]; gotoxy_fsg(Nfsg+1,i);cout<<C[4];
			gotoxy_fsg(i,0);cout<<C[3]; gotoxy_fsg(i,Nfsg+1);cout<<C[3];
		}
		gotoxy_fsg(0,0);cout<<C[5]; gotoxy_fsg(0,Nfsg+1);cout<<C[6];
		gotoxy_fsg(Nfsg+1,0);cout<<C[7]; gotoxy_fsg(Nfsg+1,Nfsg+1);cout<<C[8];
		color_fsg(3);
		for(int i=1;i<=Nfsg;i++){
			for(int j=1;j<=Nfsg;j++)
			{
				gotoxy_fsg(i,j); cout<<C[2];
			}
		}
		nx=ny=Nfsg/2+1; gotoxy_fsg(nx,ny);
	}
	void _drop_fsg(long long x,long long i,long long j)
	{
		m[i][j]=x;
		gotoxy_fsg(i,j);
		color_fsg(15); cout<<C[x];
	}
	long long check(){
		for(int i=1;i<=Nfsg;i++){
			for(int j=1;j<=Nfsg;j++)
			{
				for (long long Fx=0,tmp,lst,xx,yy; Fx<4; Fx++) 
					if(m[i][j]!=-1){
						xx=i,yy=j,tmp=0,lst=m[i][j];
						for (long long k=1; k<=5; k++){
							if (xx<1||yy<1||xx>Nfsg || yy>Nfsg) break;
							if (m[xx][yy]==(lst^1)){break;}
							if (m[xx][yy]==lst) tmp++;
						xx+=fx[Fx][0],yy+=fx[Fx][1];
						}
					if (tmp==5){
						return lst;
					}
				}
			}
		
		}
		return -1;
	}
	long long arnd(long long x,long long y){
		long long cnt=0;
		for (long long i=x-1; i<=x+1; i++) if (i>0 && i<=Nfsg)
		for (long long j=y-1; j<=y+1; j++) if (j>0 && j<=Nfsg)
		if (m[i][j]>-1) cnt++;
		return cnt;
	}
	void get_val_fsg(long long x,long long y,long long &val){
		val=0;
		for(int i=1;i<=Nfsg;i++)
		{
			for(int j=1;j<=Nfsg;j++)
			{
				for (long long Fx=0,tmp,tk,xx,yy; Fx<4; Fx++)
				{
					xx=i,yy=j,tmp=tk=0;
					for (long long k=1; k<=5; k++)
					{
						if (xx>Nfsg || yy>Nfsg){tmp=0; break;}
						if (m[xx][yy]==(x^1)){tmp=0; break;}
						if (m[xx][yy]==x) tmp++,tk+=(1<<(k-1));
						xx+=fx[Fx][0],yy+=fx[Fx][1];
					}
					switch(tmp){
						case 5:
							val+=8000000000; break;
						case 4:
							val+=1000+350*y; break;
						case 3:
							val+=(tk==14)?(300+600*y):(300+200*y); break;
						case 2:
							val+=3+2*y; break;
						case 1:
							val+=1+y; break;
					}
				}
			}
		}
	}
	void AI_fsg(long long x){
		//bi/bj 必须先初始化: 棋盘下满时循环里一个空位都找不到, 它们会一直是垃圾值,
		//后面 _drop_fsg 拿它当下标就会写到数组外面。初始化为 0 并在落子前检查。
		long long best,brnd,bi=0,bj=0,v1,v2,kkk;
		best=-2147483647;
		brnd=-2147483647;
		for(int i=1;i<=Nfsg;i++)
		{
			for(int j=1;j<=Nfsg;j++)
			{
				if (m[i][j]==-1)
				{
					m[i][j]=x;
					get_val_fsg(x,10,v1); //gotoxy_fsg(Nfsg+5,Nfsg/2);printf("%d ",v1);
					get_val_fsg(x^1,80,v2); //gotoxy_fsg(Nfsg+5,Nfsg/2+1);printf("%d ",v2);
					if (v1-v2>best) bi=i,bj=j,best=v1-v2;
					if (v1-v2==best)
					if ((kkk=arnd(i,j))>brnd)
						brnd=kkk,bi=i,bj=j;
					m[i][j]=-1;
				}
			}
		} 
		if(bi<1||bi>Nfsg||bj<1||bj>Nfsg)
		{
			return;   //棋盘已经下满, 没有可落子的位置
		}
		_drop_fsg(x,bi,bj);
	}
	void HM_fsg(long long x){
		char ch=getch();
		for (;;ch=getch())
		{
			if (ch=='w') {if (ny>1) ny--;}
			else if (ch=='s') {if (ny<Nfsg) ny++;}
			else if (ch=='a') {if (nx>1) nx--;}
			else if (ch=='d') {if (nx<Nfsg)nx++;}
			else if (m[nx][ny]==-1){_drop_fsg(x,nx,ny); return;}
			gotoxy_fsg(nx,ny);
		}
	}
} A; 
void five_stones_go()//main
{
	clearScreen();
	cout<<Z("五子棋-游戏规则: \n移动: [向上 w][向下 s][向左 a][向右 d][落子 Space空格]\n获胜条件: 一行/一列/一斜条上连续五个子\n您执棋: 默认黑棋","Gomoku rules: \nMove: [w up][s down][a left][d right][Space to place]\nWin: five stones in a row, column or diagonal\nYou play: black by default");
	Sleep(5000);
	clearScreen(); 
	//main↓ 
	for (;;)
	{
		A.reset_fsg();
		for (GG=-1;;)
		{
			gotoxy_fsg(A.nx,A.ny);
			A.HM_fsg(0); GG=A.check(); if (GG>-1) break;
			A.AI_fsg(1); GG=A.check(); if (GG>-1) break;
		}
		gotoxy_fsg(5,Nfsg+3);
		if (GG==0) printf("Player win!");
		if (GG==1) printf("AI wins!");
		Sleep(3000);
		break;
		/*while (kbhit()) 
		getch();
		Sleep(500);
		gotoxy_fsg(5,Nfsg+3);
		Sleep(2000); */
	}
	
} 
//外部程序-五子棋↑
